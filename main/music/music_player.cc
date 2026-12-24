// The queue and the task that plays it. See also music_requests.cc and music_search.cc.
#include "music_player.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/idf_additions.h>

#include <ctime>

#include "application.h"
#include "board.h"
#include "display.h"
#include "music_decoder.h"
#include "music_download.h"
#include "music_util.h"

#define TAG "MusicPlayer"

using music::NowMs;

namespace {
constexpr size_t kFirstBufferBytes = 20 * 1024;  // Enough to start with
constexpr size_t kRefillBytes = 48 * 1024;       // After the stream ran dry
constexpr uint32_t kBlockMs = 60;
}  // namespace

MusicPlayer& MusicPlayer::GetInstance() {
    static MusicPlayer instance;
    return instance;
}

void MusicPlayer::AddProvider(std::unique_ptr<MusicProvider> provider) {
    providers_.push_back(std::move(provider));
}

void MusicPlayer::StartTask() {
    MusicDecoder::RegisterFormats();
    xTaskCreatePinnedToCoreWithCaps([](void* arg) { static_cast<MusicPlayer*>(arg)->Run(); },
                                    "music", 24 * 1024, this, 4, &task_, 0, MALLOC_CAP_SPIRAM);
}

void MusicPlayer::Start(std::vector<MusicTrack> tracks, EndChat end, uint32_t asked_ms) {
    CloseMenu();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_ = std::move(tracks);
        index_ = 0;
    }
    generation_++;
    requested_ms_ = asked_ms != 0 ? asked_ms : NowMs();
    Resume(end);
}

void MusicPlayer::Resume(EndChat end) {
    end_request_ = end;
    mode_ = Mode::kPlaying;
    Board::GetInstance().SetPowerSaveLevel(PowerSaveLevel::PERFORMANCE);
    xTaskNotifyGive(task_);
}

bool MusicPlayer::Skip(int step) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty() || (step < 0 && index_ == 0) || (step > 0 && index_ + 1 >= queue_.size())) {
        return false;
    }
    index_ += step;
    skipped_ = step > 0;
    generation_++;
    return true;
}

bool MusicPlayer::MayPlay() {
    auto& app = Application::GetInstance();
    const auto state = app.GetDeviceState();
    if (mode_ != Mode::kPlaying || held_) {
        return false;
    }
    if (const auto request = end_request_.exchange(EndChat::kNo); request != EndChat::kNo) {
        ending_ = request;
        heard_reply_ = false;
        quiet_since_ms_ = NowMs();
    }
    if (state == kDeviceStateIdle) {
        ending_ = EndChat::kNo;
        return true;
    }
    if (ending_ == EndChat::kNo ||
        (state != kDeviceStateSpeaking && state != kDeviceStateListening)) {
        return false;
    }

    bool done;
    if (ending_ == EndChat::kNow) {
        // The server announces its reply right after the text. Closing before that would let the
        // late announcement put the device back into the speaking state.
        done = state == kDeviceStateSpeaking || NowMs() - quiet_since_ms_ > 1200;
    } else {
        // Let the spoken reply finish, but do not wait for one that is slow to come.
        if (!app.GetAudioService().IsPlaybackIdle()) {
            heard_reply_ = true;
            quiet_since_ms_ = NowMs();
        }
        done = NowMs() - quiet_since_ms_ > 3000 ||
               (heard_reply_ && state == kDeviceStateListening && NowMs() - quiet_since_ms_ > 100);
    }
    if (done) {
        ending_ = EndChat::kNo;
        app.Schedule([]() { Application::GetInstance().EndConversation(); });
    }
    return false;
}

void MusicPlayer::Run() {
    while (true) {
        if (mode_ == Mode::kStopped) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        const uint32_t generation = generation_;
        MusicTrack track;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            track = queue_[index_];
        }
        heard_ms_ = 0;
        skipped_ = false;
        const bool completed = PlayTrack(track, generation);
        const int heard = completed ? 100
                          : track.duration_s > 0
                              ? static_cast<int>(heard_ms_ / 10 / track.duration_s)
                              : 50;
        // Stopping early says nothing about the song; skipping it does.
        if (!track.live && heard_ms_ > 0 && (heard >= 20 || skipped_)) {
            Application::GetInstance().Schedule([this, track, heard]() {
                taste_.Record(track, heard, time(nullptr));
                SaveTaste();
            });
        }
        if (generation != generation_) {
            continue;  // Another song was chosen, or playback was stopped.
        }
        ESP_LOGI(TAG, "%s: %s", completed ? "Finished" : "Failed", track.title.c_str());
        if (!Skip(1)) {
            mode_ = Mode::kStopped;
            Application::GetInstance().Schedule([]() {
                if (Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
                    auto& board = Board::GetInstance();
                    board.GetDisplay()->SetEmotion("neutral");
                    board.GetDisplay()->ClearChatMessages();
                    board.SetPowerSaveLevel(PowerSaveLevel::LOW_POWER);
                }
            });
        }
    }
}

void MusicPlayer::ShowTrack(const MusicTrack& track) {
    Application::GetInstance().Schedule([text = track.title + " - " + track.artist]() {
        auto& board = Board::GetInstance();
        board.SetPowerSaveLevel(PowerSaveLevel::PERFORMANCE);
        if (Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
            board.GetDisplay()->SetEmotion("happy");
            board.GetDisplay()->SetChatMessage("assistant", text.c_str());
        }
    });
}

bool MusicPlayer::PlayTrack(const MusicTrack& track, uint32_t generation) {
    const auto download = MusicDownload::Start(track, searching_);
    if (download == nullptr) {
        return false;
    }
    const uint32_t output_rate = Board::GetInstance().GetAudioCodec()->output_sample_rate();
    MusicDecoder decoder(track, output_rate);
    std::vector<uint8_t> input(4096);
    std::vector<int16_t> pending;
    bool audible = false;
    bool buffering = true;
    size_t enough = kFirstBufferBytes;
    bool completed = false;

    while (!decoder.failed() && generation == generation_) {
        if (!MayPlay()) {
            audible = false;
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        if (buffering && !download->finished() && download->available() < enough) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        buffering = false;
        if (!audible) {
            audible = true;
            ShowTrack(track);
        }

        const size_t size = download->Read(input.data(), input.size());
        if (size == 0) {
            if (download->finished() && download->available() == 0) {
                completed = !download->failed();
                break;
            }
            buffering = true;
            if (heard_ms_ > 0) {
                enough = kRefillBytes;
                ESP_LOGW(TAG, "Stream ran dry after %lu ms", heard_ms_);
            }
            continue;
        }
        decoder.Feed(input.data(), size);
        while (generation == generation_ && decoder.Next(pending)) {
            if (!PushBlocks(pending, output_rate * kBlockMs / 1000, generation)) {
                audible = false;
            }
        }
    }
    download->Cancel();
    return completed;
}

bool MusicPlayer::PushBlocks(std::vector<int16_t>& pending, size_t block, uint32_t generation) {
    bool uninterrupted = true;
    while (pending.size() >= block && generation == generation_) {
        if (!MayPlay()) {
            uninterrupted = false;
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        std::vector<int16_t> pcm(pending.begin(), pending.begin() + block);
        if (Application::GetInstance().GetAudioService().PushPcm(std::move(pcm))) {
            pending.erase(pending.begin(), pending.begin() + block);
            heard_ms_ += kBlockMs;
            if (generation != generation_) {
                break;  // That was the end of the old song, not the first sound of the new one
            }
            if (const uint32_t asked = requested_ms_.exchange(0); asked != 0) {
                ESP_LOGI(TAG, "First sound after %lu ms", NowMs() - asked);
            }
        }
    }
    return uninterrupted;
}
