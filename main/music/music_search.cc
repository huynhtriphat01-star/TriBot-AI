// How MusicPlayer finds something to play: by song or artist, by occasion, or from what it learned.
#include "music_player.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/idf_additions.h>
#include <freertos/semphr.h>

#include <algorithm>
#include <ctime>

#include "application.h"
#include "audius_provider.h"
#include "board.h"
#include "display.h"
#include "music_match.h"
#include "music_util.h"
#include "song_identifier.h"

#define TAG "MusicPlayer"

using music::Json;
using music::NowMs;

namespace {
constexpr int kSearchWaitMs = 6000;

// The national broadcaster's music channel, streamed by the broadcaster itself.
constexpr char kStationName[] = "VOV3 - Âm nhạc";
constexpr char kStationUrl[] = "https://str.vov.gov.vn/vovlive/vov3.sdp_aac/playlist.m3u8";
}  // namespace

// Shared by the main task and the search task; the last owner frees it.
struct MusicPlayer::Search {
    MusicPlayer* player;
    uint32_t id;
    uint32_t asked_ms;
    MusicQuery query;
    std::string kind;  // Set instead of `query` for a collection
    MusicTaste taste;  // A copy, because the original belongs to the main task
    std::string source;
    std::vector<MusicTrack> tracks;
    std::vector<std::pair<const char*, std::string>> answer;
    SemaphoreHandle_t done = xSemaphoreCreateBinary();
    std::atomic<bool> late{false};  // The main task has stopped waiting
    ~Search() { vSemaphoreDelete(done); }
};

std::string MusicPlayer::Play(const MusicQuery& query) {
    if (menu_answers_) {
        return DescribeMenu();
    }
    if (query.song.empty() && query.artist.empty()) {
        return PlayCollection("surprise");
    }
    if (query.song.empty() && query.artist.find(',') != std::string::npos && LoadMenu()) {
        std::string artists = query.artist;
        for (size_t at; (at = artists.find(',')) != std::string::npos;) {
            artists.replace(at, 1, " với ");
        }
        const auto choice = menu_->Mix("mix " + artists);
        if (choice.kind != music::Menu::Choice::Kind::kPlay) {
            return Json({{"status", "not_available"}, {"stored", DescribeMenu()}});
        }
        PlayChoice(choice, EndChat::kAfterReply);
        return Json({{"status", "playing"}});
    }
    return RunSearch(query, "");
}

std::string MusicPlayer::RunSearch(const MusicQuery& query, const std::string& kind) {
    auto search = std::make_shared<Search>();
    search->player = this;
    search->id = ++search_id_;
    search->query = query;
    search->kind = kind;
    search->taste = taste_;
    search->asked_ms = NowMs();
    auto* holder = new std::shared_ptr<Search>(search);
    searching_++;
    Board::GetInstance().SetPowerSaveLevel(PowerSaveLevel::PERFORMANCE);
    if (xTaskCreateWithCaps(SearchTask, "music_find", 10 * 1024, holder, 4, nullptr,
                            MALLOC_CAP_SPIRAM) != pdPASS) {
        delete holder;
        searching_--;
        return Json({{"status", "unreachable"}});
    }
    if (xSemaphoreTake(search->done, pdMS_TO_TICKS(kSearchWaitMs)) != pdTRUE) {
        search->late = true;
        // It may have finished in between.
        if (xSemaphoreTake(search->done, 0) != pdTRUE) {
            return Json({{"status", "searching"}});
        }
    }
    if (!search->tracks.empty()) {
        const MusicTrack first = search->tracks.front();
        Start(std::move(search->tracks), EndChat::kAfterReply, search->asked_ms);
        return Json({{"status", "playing"},
                     {"title", first.title},
                     {"artist", first.artist},
                     {"source", search->source}});
    }
    return Json(search->answer);
}

void MusicPlayer::SearchTask(void* arg) {
    {
        std::unique_ptr<std::shared_ptr<Search>> holder(static_cast<std::shared_ptr<Search>*>(arg));
        auto search = *holder;
        auto& self = *search->player;
        {
            std::lock_guard<std::mutex> lock(self.search_mutex_);
            if (search->id != self.search_id_) {
                search->answer = {{"status", "cancelled"}};
            } else if (search->kind.empty()) {
                self.SearchSong(*search);
            } else {
                const bool reached = search->kind == "trending"
                                         ? AudiusTrending(search->tracks)
                                         : self.moods_.Find(search->kind, search->tracks);
                std::erase_if(search->tracks, [&](const MusicTrack& track) {
                    return search->taste.IsDisliked(track);
                });
                search->source = search->kind;
                search->answer = {{"status", reached ? "nothing_yet" : "unreachable"}};
            }
        }
        self.searching_--;
        if (search->tracks.empty()) {
            Application::GetInstance().Schedule([&self]() {
                if (!self.IsBusy() &&
                    Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
                    Board::GetInstance().SetPowerSaveLevel(PowerSaveLevel::LOW_POWER);
                }
            });
        }
        xSemaphoreGive(search->done);
        // Whoever takes the semaphore first delivers the result.
        if (search->late && xSemaphoreTake(search->done, 0) == pdTRUE &&
            search->id == self.search_id_) {
            Application::GetInstance().Schedule([&self, search]() {
                if (search->id != self.search_id_) {
                    return;
                }
                if (!search->tracks.empty()) {
                    self.Start(std::move(search->tracks), EndChat::kAfterReply, search->asked_ms);
                } else {
                    Board::GetInstance().GetDisplay()->ShowNotification("Không tìm được nguồn phát",
                                                                        5000);
                }
            });
        }
    }
    vTaskDeleteWithCaps(nullptr);
}

void MusicPlayer::SearchSong(Search& search) {
    const MusicQuery& query = search.query;
    bool reached = true;
    bool identified = false;
    std::vector<MusicTrack> known;
    std::vector<std::string> credits;
    for (auto& provider : providers_) {
        std::vector<MusicTrack> tracks;
        const bool ok = provider->Search(query, tracks);
        ESP_LOGI(TAG, "%s: %s, %u matches", provider->name(), ok ? "reached" : "unreachable",
                 static_cast<unsigned>(tracks.size()));
        reached &= ok;
        search.source = provider->name();
        if (query.song.empty()) {
            if (!query.newest) {
                search.taste.Rank(tracks);
            }
            if (!tracks.empty()) {
                search.tracks = std::move(tracks);
                return;
            }
            continue;
        }
        if (!tracks.empty() && query.artist.empty() && !tracks.front().trusted) {
            // Only the title is known, and anybody may upload under any title. Take it for the song
            // that is meant only if its artist is one who recorded that song.
            if (!identified) {
                identified = true;
                music::DescribeSong(query.song, credits);
                if (credits.empty()) {
                    music::Identify(query, known);
                }
            }
            std::erase_if(tracks, [&](const MusicTrack& track) {
                const bool credited =
                    std::any_of(credits.begin(), credits.end(), [&](const std::string& credit) {
                        return music::CreditNames(credit, track.artist);
                    });
                return !track.trusted && !credited &&
                       std::none_of(known.begin(), known.end(), [&](const MusicTrack& real) {
                           return music::SameArtist(real.artist, track.artist);
                       });
            });
        }
        if (tracks.empty()) {
            continue;
        }
        // Several artists with equally good matches: the owner's taste decides, or the owner does.
        const auto other = std::find_if(tracks.begin(), tracks.end(), [&](const MusicTrack& track) {
            return track.data == nullptr && track.score + 10 >= tracks.front().score &&
                   !music::SameArtist(track.artist, tracks.front().artist);
        });
        if (query.artist.empty() && other != tracks.end() && tracks.front().data == nullptr) {
            const int first_liking = search.taste.ArtistScore(tracks.front().artist);
            const int other_liking = search.taste.ArtistScore(other->artist);
            if (std::abs(first_liking - other_liking) < 20) {
                search.answer = {{"status", "ambiguous"},
                                 {"title", tracks.front().title},
                                 {"options", tracks.front().artist + "; " + other->artist}};
                return;
            }
            if (other_liking > first_liking) {
                std::iter_swap(tracks.begin(), other);
            }
        }
        search.tracks = std::move(tracks);
        return;
    }
    if (!reached) {
        search.answer = {{"status", "unreachable"}};
        return;
    }
    search.answer = {{"status", "not_available"}, {"title", query.song}, {"artist", query.artist}};
    if (!credits.empty()) {
        search.answer[2].second = credits.front();
    } else if (!known.empty()) {
        search.answer[2].second = known.front().artist;
    }
}

std::vector<MusicTrack> MusicPlayer::Resolve(const std::vector<MusicTaste::Entry>& entries) {
    std::vector<MusicTrack> tracks;
    for (const auto& entry : entries) {
        MusicTrack track;
        track.title = entry.title;
        track.artist = entry.artist;
        track.url = entry.url;
        if (track.url.empty()) {
            // A stored song; the first provider answers from flash.
            std::vector<MusicTrack> stored;
            providers_.front()->Search({entry.title, ""}, stored);
            if (stored.empty() || music::Fold(stored.front().title) != music::Fold(entry.title)) {
                continue;
            }
            track = stored.front();
        }
        tracks.push_back(std::move(track));
    }
    return tracks;
}

bool MusicPlayer::Collect(const std::string& kind, std::vector<MusicTrack>& tracks) {
    if (kind == "favorites") {
        tracks = Resolve(taste_.Favorites());
    } else if (kind == "yesterday") {
        tracks = Resolve(taste_.Yesterday(time(nullptr)));
    } else if (kind == "last") {
        if (const auto* last = taste_.Last(); last != nullptr) {
            tracks = Resolve({*last});
        }
    } else if (kind == "radio") {
        MusicTrack station;
        station.title = kStationName;
        station.artist = "Đài Tiếng nói Việt Nam";
        station.url = kStationUrl;
        station.live = true;
        tracks.push_back(std::move(station));
    } else {
        return false;
    }
    return true;
}

std::string MusicPlayer::PlayCollection(const std::string& kind) {
    if (menu_answers_) {
        return DescribeMenu();
    }
    if (kind == "list") {
        return OpenMenu() ? DescribeMenu() : Json({{"status", "nothing_yet"}});
    }
    std::vector<MusicTrack> tracks;
    if (kind == "surprise") {
        Collect("favorites", tracks);
        if (tracks.empty()) {
            Collect("radio", tracks);
        }
    } else if (!Collect(kind, tracks)) {
        return RunSearch({}, kind);
    }
    if (tracks.empty()) {
        return Json({{"status", "nothing_yet"}});
    }
    const MusicTrack first = tracks.front();
    Start(std::move(tracks), EndChat::kAfterReply);
    return Json({{"status", "playing"}, {"title", first.title}, {"artist", first.artist}});
}
