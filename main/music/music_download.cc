#include "music_download.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/idf_additions.h>

#include <algorithm>
#include <vector>

#include "hls_stream.h"
#include "music_http.h"

#define TAG "MusicDownload"

namespace {
constexpr size_t kBufferBytes = 384 * 1024;  // ~10 s at 320 kbit/s, in PSRAM
constexpr size_t kEnoughBytes = 48 * 1024;   // Others may use the network above this
constexpr int kMaxReconnects = 5;
}  // namespace

MusicDownload::MusicDownload(const MusicTrack& track, const std::atomic<int>& give_way)
    : url_(track.url),
      data_(track.data),
      size_(track.size),
      live_(track.live),
      give_way_(give_way),
      buffer_(xStreamBufferCreateWithCaps(kBufferBytes, 1, MALLOC_CAP_SPIRAM)) {}

MusicDownload::~MusicDownload() {
    if (buffer_ != nullptr) {
        vStreamBufferDeleteWithCaps(buffer_);
    }
}

std::shared_ptr<MusicDownload> MusicDownload::Start(const MusicTrack& track,
                                                    const std::atomic<int>& give_way) {
    std::shared_ptr<MusicDownload> download(new MusicDownload(track, give_way));
    if (download->buffer_ == nullptr) {
        return nullptr;
    }
    auto* holder = new std::shared_ptr<MusicDownload>(download);
    if (xTaskCreateWithCaps(Task, "music_http", 10 * 1024, holder, 3, nullptr, MALLOC_CAP_SPIRAM) !=
        pdPASS) {
        delete holder;
        return nullptr;
    }
    return download;
}

void MusicDownload::Task(void* arg) {
    {
        std::unique_ptr<std::shared_ptr<MusicDownload>> holder(
            static_cast<std::shared_ptr<MusicDownload>*>(arg));
        auto& self = **holder;
        if (self.live_) {
            self.FetchStation();
        } else {
            self.FetchFile();
        }
        self.finished_ = true;
    }
    vTaskDeleteWithCaps(nullptr);
}

size_t MusicDownload::Read(uint8_t* data, size_t size) {
    return xStreamBufferReceive(buffer_, data, size, pdMS_TO_TICKS(100));
}

void MusicDownload::Store(const void* data, size_t size) {
    const auto* bytes = static_cast<const uint8_t*>(data);
    for (size_t sent = 0; sent < size && !cancelled_;) {
        sent += xStreamBufferSend(buffer_, bytes + sent, std::min<size_t>(size - sent, 4096),
                                  pdMS_TO_TICKS(200));
    }
}

void MusicDownload::FetchFile() {
    if (data_ != nullptr) {
        Store(data_, size_);
        return;
    }
    std::vector<char> chunk(4096);
    size_t offset = 0;
    int reconnects = 0;
    while (!cancelled_) {
        auto http = music::OpenUrl(url_, offset);
        const size_t remaining = http ? http->GetBodyLength() : 0;
        size_t received = 0;
        bool ended = false;
        while (http && !cancelled_) {
            if (give_way_ > 0 && xStreamBufferBytesAvailable(buffer_) > kEnoughBytes) {
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }
            auto size = http->Read(chunk.data(), chunk.size());
            if (!size || *size < 0) {
                break;
            }
            if (*size == 0) {
                ended = remaining == 0 || received >= remaining;
                break;
            }
            Store(chunk.data(), *size);
            received += *size;
            offset += *size;
        }
        if (http) {
            http->Close();
        }
        if (ended || cancelled_) {
            break;
        }
        // Long pauses make servers drop the connection; carry on from the same byte.
        if (++reconnects > kMaxReconnects) {
            failed_ = true;
            break;
        }
        ESP_LOGW(TAG, "Reconnecting at byte %u", static_cast<unsigned>(offset));
        vTaskDelay(pdMS_TO_TICKS(500 * reconnects));
    }
}

void MusicDownload::FetchStation() {
    std::vector<char> chunk(4096);
    std::string url = url_;
    uint32_t next = 0;  // Sequence number of the next segment to fetch
    int failures = 0;
    while (!cancelled_ && failures <= kMaxReconnects) {
        auto http = music::OpenUrl(url);
        if (!http) {
            failures++;
            vTaskDelay(pdMS_TO_TICKS(500 * failures));
            continue;
        }
        const auto playlist = music::ParseHls(http->ReadAll(), url);
        music::Recycle(std::move(http), url);
        if (!playlist.variant.empty()) {
            // Counted, because a broken station might list itself for ever
            failures++;
            url = playlist.variant;
            continue;
        }
        bool fetched = false;
        for (size_t i = 0; i < playlist.segments.size() && !cancelled_; i++) {
            const uint32_t sequence = playlist.sequence + i;
            // A number far below the expected one means that the station restarted its count.
            if (sequence < next && next - sequence < 1000) {
                continue;
            }
            http = music::OpenUrl(playlist.segments[i]);
            if (!http) {
                break;
            }
            bool whole = false;
            while (!cancelled_) {
                auto size = http->Read(chunk.data(), chunk.size());
                if (!size || *size <= 0) {
                    whole = size && *size == 0;
                    break;
                }
                Store(chunk.data(), *size);
            }
            if (whole) {
                music::Recycle(std::move(http), playlist.segments[i]);
            } else {
                http->Close();
            }
            next = sequence + 1;
            fetched = true;
            failures = 0;
        }
        if (playlist.ended) {
            return;
        }
        if (!fetched) {
            failures += playlist.segments.empty();
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }
    failed_ = !cancelled_;
}
