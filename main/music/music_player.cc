#include "music_player.h"

#include <esp_aac_dec.h>
#include <esp_ae_rate_cvt.h>
#include <esp_audio_simple_dec.h>
#include <esp_audio_simple_dec_default.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_mp3_dec.h>
#include <esp_opus_dec.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <cJSON.h>
#include <freertos/idf_additions.h>
#include <freertos/semphr.h>
#include <freertos/stream_buffer.h>

#include <algorithm>
#include <cstring>
#include <ctime>

#include "application.h"
#include "audius_provider.h"
#include "board.h"
#include "catalog_provider.h"
#include "cjson_utils.h"
#include "display.h"
#include "hls_stream.h"
#include "mcp_server.h"
#include "music_http.h"
#include "music_intent.h"
#include "music_match.h"
#include "settings.h"
#include "song_identifier.h"
#include "user_store.h"

#define TAG "MusicPlayer"

namespace {
constexpr size_t kBufferBytes = 384 * 1024;      // ~10 s at 320 kbit/s, in PSRAM
constexpr size_t kFirstBufferBytes = 20 * 1024;  // Enough to start with
constexpr size_t kPrebufferBytes = 48 * 1024;    // After the stream ran dry
constexpr int kMaxReconnects = 5;
constexpr int kSearchWaitMs = 6000;
constexpr uint64_t kMenuUs = 60 * 1000 * 1000;  // The list leaves the screen after this

// The national broadcaster's music channel, streamed by the broadcaster itself.
constexpr char kStationName[] = "VOV3 - Âm nhạc";
constexpr char kStationUrl[] = "https://str.vov.gov.vn/vovlive/vov3.sdp_aac/playlist.m3u8";

uint32_t NowMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

std::string Json(std::initializer_list<std::pair<const char*, std::string>> fields) {
    CJsonUniquePtr root(cJSON_CreateObject());
    for (const auto& [key, value] : fields) {
        cJSON_AddStringToObject(root.get(), key, value.c_str());
    }
    CJsonStringUniquePtr text(cJSON_PrintUnformatted(root.get()));
    return text ? text.get() : "{}";
}
}  // namespace

// Shared by the player and one download task; the last owner frees it.
struct MusicPlayer::Download {
    std::string url;
    const uint8_t* data = nullptr;
    size_t size = 0;
    bool live = false;
    MusicPlayer* player = nullptr;
    StreamBufferHandle_t buffer = nullptr;
    std::atomic<bool> cancelled{false};
    std::atomic<bool> finished{false};
    std::atomic<bool> failed{false};
    ~Download() {
        if (buffer != nullptr) {
            vStreamBufferDeleteWithCaps(buffer);
        }
    }
};

MusicPlayer& MusicPlayer::GetInstance() {
    static MusicPlayer instance;
    return instance;
}

void MusicPlayer::AddProvider(std::unique_ptr<MusicProvider> provider) {
    providers_.push_back(std::move(provider));
}

void MusicPlayer::RegisterTools() {
    esp_mp3_dec_register();
    esp_aac_dec_register();
    esp_opus_dec_register();
    esp_audio_simple_dec_register_default();
    xTaskCreatePinnedToCoreWithCaps([](void* arg) { static_cast<MusicPlayer*>(arg)->Run(); },
                                    "music", 24 * 1024, this, 4, &task_, 0, MALLOC_CAP_SPIRAM);

    std::string taste = user_store::Load("taste");
    if (taste.empty()) {
        // Kept in the system partition before the personal one existed
        taste = Settings("music").GetString("taste");
        if (!taste.empty() && user_store::Save("taste", taste)) {
            Settings("music", true).EraseKey("taste");
        }
    }
    taste_.Load(taste);

    auto& mcp = McpServer::GetInstance();
    mcp.AddTool(
        "self.music.play",
        "Search online for a song and play the whole track on this device. This is the only way to "
        "play "
        "music here; use it whenever the user asks for a song, an artist or a kind of music, in "
        "any "
        "language (Vietnamese: mở nhạc, phát bài, nghe bài).\n"
        "Args:\n"
        "  `song`: Song title exactly as the user said it, with Vietnamese diacritics; correct an "
        "obvious "
        "speech recognition error. Empty to play songs by the artist. Add words such as remix or "
        "cover only "
        "if the user asked for them.\n"
        "  `artist`: Artist name, empty if the user named none; never guess it. To mix (trộn) the "
        "stored songs "
        "of several artists, give their names separated by commas and leave `song` empty.\n"
        "  `newest`: true for the artist's latest song.\n"
        "Return: `status` is one of\n"
        "  `playing`: answer in one very short sentence; music starts after you finish speaking.\n"
        "  `ambiguous`: ask which of `options` is meant, then call again with that artist.\n"
        "  `not_available`: no free and licensed source streams it. Say so honestly in one "
        "sentence and "
        "offer Vietnamese music radio (self.music.play_collection). If the title looks misheard, "
        "ask for it "
        "again. Never start something else unasked and never pretend that it is playing.\n"
        "  `searching`: say that you are still looking; music starts by itself if it is found.\n"
        "  `unreachable`: the internet connection failed.",
        PropertyList({Property("song", kPropertyTypeString, std::string()),
                      Property("artist", kPropertyTypeString, std::string()),
                      Property("newest", kPropertyTypeBoolean, false)}),
        [this](const PropertyList& properties) -> ReturnValue {
            return Play({properties["song"].value<std::string>(),
                         properties["artist"].value<std::string>(),
                         properties["newest"].value<bool>()});
        });
    mcp.AddTool(
        "self.music.play_collection",
        "Play music when the user names no song or artist.\n"
        "Args:\n"
        "  `kind`: `list` shows a numbered list of the stored songs to choose from (muốn nghe "
        "nhạc, có bài gì), `favorites` (bài tôi thích), `last` (bài lúc nãy), `yesterday` (bài hôm "
        "qua), `radio` "
        "(live Vietnamese music radio VOV3: nhạc Việt, nhạc trẻ, mở đài), `trending` "
        "(international chart "
        "of the week), `surprise` (tự chọn nhạc), or for an occasion that the user mentioned "
        "`focus`, "
        "`sleep`, `workout`, `happy`, `sad` or `relax`. Do not guess the user's mood; ask.\n"
        "Return: `playing` as for self.music.play, or `nothing_yet` when nothing has been learned "
        "so far.",
        PropertyList({Property("kind", kPropertyTypeString)}),
        [this](const PropertyList& properties) -> ReturnValue {
            return PlayCollection(properties["kind"].value<std::string>());
        });
    mcp.AddTool(
        "self.music.rate",
        "Remember that the user likes or dislikes the current song. Disliked songs are not chosen "
        "again.",
        PropertyList({Property("like", kPropertyTypeBoolean)}),
        [this](const PropertyList& properties) -> ReturnValue {
            return Json({{"status",
                          Judge(properties["like"].value<bool>() ? 1 : -1) ? "saved" : "no_song"}});
        });
    mcp.AddTool("self.music.forget",
                "Erase the listening history and learned taste, only when the user asks for it.",
                PropertyList(), [this](const PropertyList&) -> ReturnValue {
                    taste_.Clear();
                    SaveTaste();
                    return Json({{"status", "erased"}});
                });
    // For the owner's own tools; the assistant in the cloud does not see it.
    mcp.AddUserOnlyTool("self.music.export_history",
                        "Get the listening history as tab-separated text.", PropertyList(),
                        [this](const PropertyList&) -> ToolResult { return taste_.Save(); });
    mcp.AddTool("self.music.control",
                "Control the music. Music is silent during a conversation and carries on by itself "
                "afterwards, so "
                "call this for every such request.\n"
                "Args:\n"
                "  `action`: `pause` (tạm dừng), `resume` (tiếp tục), `stop` (dừng, tắt nhạc), "
                "`next` (bài tiếp "
                "theo, chuyển bài) or `previous` (bài trước).",
                PropertyList({Property("action", kPropertyTypeString)}),
                [this](const PropertyList& properties) -> ReturnValue {
                    return Control(properties["action"].value<std::string>());
                });
    mcp.AddTool("self.music.get_status",
                "Get the current song and whether music is playing, paused or stopped.",
                PropertyList(), [this](const PropertyList&) -> ReturnValue { return Status(); });
    mcp.AddUserOnlyTool("self.music.set_catalog_url",
                        "Set the URL of the owner's own MP3 catalog (JSON).",
                        PropertyList({Property("url", kPropertyTypeString)}),
                        [](const PropertyList& properties) -> ToolResult {
                            CatalogProvider::SetUrl(properties["url"].value<std::string>());
                            return true;
                        });
}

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
    CJsonUniquePtr root(cJSON_CreateObject());
    for (const auto& [key, value] : search->answer) {
        cJSON_AddStringToObject(root.get(), key, value.c_str());
    }
    CJsonStringUniquePtr text(cJSON_PrintUnformatted(root.get()));
    return text ? text.get() : "{}";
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

bool MusicPlayer::Judge(int opinion) {
    MusicTrack track;
    if (mode_ != Mode::kStopped) {
        std::lock_guard<std::mutex> lock(mutex_);
        track = queue_[index_];
    } else if (const auto* last = taste_.Last(); last != nullptr) {
        track.title = last->title;
        track.artist = last->artist;
        track.url = last->url;
    }
    if (track.title.empty() || track.live) {
        return false;
    }
    taste_.SetOpinion(track, opinion, time(nullptr));
    SaveTaste();
    ESP_LOGI(TAG, "%s: %s", opinion > 0 ? "Liked" : "Disliked", track.title.c_str());
    if (opinion < 0 && mode_ != Mode::kStopped && !Skip(1)) {
        Control("stop");
    }
    return true;
}

void MusicPlayer::SaveTaste() { user_store::Save("taste", taste_.Save()); }

bool MusicPlayer::LoadMenu() {
    if (menu_ == nullptr) {
        std::vector<MusicTrack> library;
        for (const auto& provider : providers_) {
            for (auto& track : provider->Library()) {
                library.push_back(std::move(track));
            }
        }
        menu_ = std::make_unique<music::Menu>(library);
    }
    return !menu_->items().empty();
}

bool MusicPlayer::OpenMenu() {
    if (!menu_view_ || !LoadMenu()) {
        return false;
    }
    menu_->Rewind();
    menu_open_ = true;
    ShowMenuPage();
    return true;
}

void MusicPlayer::ShowMenuPage() {
    menu_view_(std::to_string(menu_->page() + 1) + "/" + std::to_string(menu_->pages()),
               menu_->Rows(), menu_->MarkedRow());
    if (menu_timer_ == nullptr) {
        esp_timer_create_args_t args = {};
        args.callback = [](void* self) {
            Application::GetInstance().Schedule(
                [self]() { static_cast<MusicPlayer*>(self)->CloseMenu(); });
        };
        args.arg = this;
        args.name = "music_menu";
        if (esp_timer_create(&args, &menu_timer_) != ESP_OK) {
            menu_timer_ = nullptr;
            return;
        }
    }
    esp_timer_stop(menu_timer_);
    esp_timer_start_once(menu_timer_, kMenuUs);
}

bool MusicPlayer::MarkNextInMenu() {
    if (!menu_open_) {
        return false;
    }
    menu_->MarkNext();
    ShowMenuPage();
    return true;
}

bool MusicPlayer::ChooseMarkedInMenu() {
    if (!menu_open_) {
        return false;
    }
    if (const auto choice = menu_->ChooseMarked();
        choice.kind == music::Menu::Choice::Kind::kPlay) {
        PlayChoice(choice, EndChat::kNow);
    }
    return true;
}

void MusicPlayer::CloseMenu() {
    if (!menu_open_) {
        return;
    }
    menu_open_ = false;
    menu_answers_ = false;
    if (menu_timer_ != nullptr) {
        esp_timer_stop(menu_timer_);
    }
    menu_view_("", {}, -1);
}

std::string MusicPlayer::DescribeMenu() {
    std::string options;
    for (const auto& item : menu_->items()) {
        options += (options.empty() ? "" : "; ") + item.label;
    }
    return Json(
        {{"status", menu_open_ ? "list_shown" : "stored"},
         {"options", options},
         {"instruction",
          "Ask in one very short sentence which one to play. Do not read the list aloud."}});
}

void MusicPlayer::PlayChoice(const music::Menu::Choice& choice, EndChat end) {
    std::vector<MusicTrack> library;
    for (const auto& provider : providers_) {
        for (auto& track : provider->Library()) {
            library.push_back(std::move(track));
        }
    }
    auto groups = choice.groups;
    if (choice.mix) {
        for (auto& group : groups) {
            for (size_t i = group.size(); i > 1; i--) {
                std::swap(group[i - 1], group[esp_random() % i]);
            }
        }
    }
    std::vector<MusicTrack> tracks;
    std::vector<bool> used(library.size(), false);
    for (const size_t song : music::Menu::Interleave(groups)) {
        used[song] = true;
        tracks.push_back(library[song]);
    }
    if (!choice.mix && tracks.size() > 1) {
        taste_.Rank(tracks);
    } else if (tracks.size() == 1) {
        // "Next" moves on through the rest.
        for (size_t i = 0; i < library.size(); i++) {
            if (!used[i]) {
                tracks.push_back(library[i]);
            }
        }
    }
    if (tracks.empty()) {
        return;
    }
    search_id_++;
    ESP_LOGI(TAG, "%s: %s, %u tracks", choice.mix ? "Mix" : "Chosen", tracks.front().title.c_str(),
             static_cast<unsigned>(tracks.size()));
    Start(std::move(tracks), end);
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

void MusicPlayer::OnUserSpeech(const std::string& text) {
    using ChoiceKind = music::Menu::Choice::Kind;
    menu_answers_ = false;
    if (menu_open_) {
        const auto choice = menu_->Choose(text);
        switch (choice.kind) {
            case ChoiceKind::kPlay:
                PlayChoice(choice, EndChat::kNow);
                return;
            case ChoiceKind::kPage:
                menu_answers_ = true;
                ShowMenuPage();
                return;
            case ChoiceKind::kClose:
                CloseMenu();
                break;
            case ChoiceKind::kNone:
                break;
        }
    }
    std::vector<MusicTrack> tracks;
    for (auto& provider : providers_) {
        provider->FindMentioned(text, tracks);
        if (!tracks.empty()) {
            search_id_++;
            ESP_LOGI(TAG, "Request understood: %s", tracks.front().title.c_str());
            Start(std::move(tracks), EndChat::kNow);
            return;
        }
    }

    if (LoadMenu()) {
        if (const auto mix = menu_->Mix(text); mix.kind == ChoiceKind::kPlay) {
            PlayChoice(mix, EndChat::kNow);
            return;
        }
        if (music::WantsMenu(text) && OpenMenu()) {
            menu_answers_ = true;
            ESP_LOGI(TAG, "List shown, %u entries", static_cast<unsigned>(menu_->items().size()));
            return;
        }
    }

    // Whatever needs no search and no answer starts here. The rest is for the assistant, which also
    // understands wordings that the rules do not.
    using Kind = music::Intent::Kind;
    const auto intent = music::ParseIntent(text);
    const char* collection = nullptr;
    switch (intent.kind) {
        case Kind::kLike:
            Judge(1);
            return;
        case Kind::kDislike:
            Judge(-1);
            return;
        case Kind::kForget:
            taste_.Clear();
            SaveTaste();
            Board::GetInstance().GetDisplay()->ShowNotification("Đã xóa lịch sử nghe nhạc", 5000);
            ESP_LOGI(TAG, "Listening history erased");
            return;
        case Kind::kFavorites:
            collection = "favorites";
            break;
        case Kind::kLast:
            collection = "last";
            break;
        case Kind::kYesterday:
            collection = "yesterday";
            break;
        case Kind::kRadio:
            collection = "radio";
            break;
        case Kind::kArtist:
            providers_.front()->Search({"", intent.artist}, tracks);
            taste_.Rank(tracks);
            break;
        default:
            break;
    }
    if (collection != nullptr) {
        Collect(collection, tracks);
    }
    if (!tracks.empty()) {
        search_id_++;
        ESP_LOGI(TAG, "Request understood: %s, %u tracks",
                 collection != nullptr ? collection : intent.artist.c_str(),
                 static_cast<unsigned>(tracks.size()));
        Start(std::move(tracks), EndChat::kNow);
        return;
    }
    if (mode_ == Mode::kStopped) {
        return;
    }
    using Command = music::Command;
    const auto command = music::ParseCommand(text);
    if (command != Command::kNone) {
        ESP_LOGI(TAG, "Player command %d", static_cast<int>(command));
    }
    switch (command) {
        case Command::kPause:
            Control("pause");
            break;
        case Command::kStop:
            Control("stop");
            break;
        case Command::kNext:
        case Command::kPrevious:
            // Going on at once also closes the chat, so the assistant cannot skip a second time.
            if (Skip(command == Command::kNext ? 1 : -1)) {
                Resume(EndChat::kNow);
            }
            break;
        case Command::kResume:
            Resume(EndChat::kNow);
            break;
        case Command::kLouder:
        case Command::kQuieter: {
            auto* codec = Board::GetInstance().GetAudioCodec();
            const int step = command == Command::kLouder ? 10 : -10;
            codec->SetOutputVolume(std::clamp(codec->output_volume() + step, 10, 100));
            Resume(EndChat::kNow);
            break;
        }
        case Command::kNone:
            break;
    }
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

std::string MusicPlayer::Control(const std::string& action) {
    if (action != "stop" && mode_ == Mode::kStopped) {
        return Json({{"status", "nothing_playing"}});
    }
    if (action == "pause") {
        mode_ = Mode::kPaused;
    } else if (action == "stop") {
        search_id_++;
        mode_ = Mode::kStopped;
        generation_++;
    } else if (action == "resume") {
        Resume(EndChat::kAfterReply);
    } else if (action == "next" || action == "previous") {
        if (!Skip(action == "next" ? 1 : -1)) {
            return Json({{"status", "no_more_songs"}});
        }
        Resume(EndChat::kAfterReply);
    } else {
        return Json({{"status", "unknown_action"}});
    }
    return Status();
}

std::string MusicPlayer::Status() {
    const Mode mode = mode_;
    if (mode == Mode::kStopped) {
        return Json({{"status", "stopped"}});
    }
    std::lock_guard<std::mutex> lock(mutex_);
    return Json({{"status", mode == Mode::kPaused ? "paused" : "playing"},
                 {"title", queue_[index_].title},
                 {"artist", queue_[index_].artist}});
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

void MusicPlayer::DownloadTask(void* arg) {
    {
        std::unique_ptr<std::shared_ptr<Download>> holder(
            static_cast<std::shared_ptr<Download>*>(arg));
        auto download = *holder;
        if (download->live) {
            DownloadStation(*download);
        } else {
            download->player->DownloadFile(*download);
        }
        download->finished = true;
    }
    vTaskDeleteWithCaps(nullptr);
}

void MusicPlayer::DownloadFile(Download& download) {
    std::vector<char> chunk(4096);
    size_t offset = 0;
    int reconnects = 0;
    for (size_t sent = 0;
         download.data != nullptr && sent < download.size && !download.cancelled;) {
        const size_t count = std::min(chunk.size(), download.size - sent);
        sent += xStreamBufferSend(download.buffer, download.data + sent, count, pdMS_TO_TICKS(200));
    }
    while (download.data == nullptr && !download.cancelled) {
        auto http = music::OpenUrl(download.url, offset);
        const size_t remaining = http ? http->GetBodyLength() : 0;
        size_t received = 0;
        bool ended = false;
        while (http && !download.cancelled) {
            if (searching_ > 0 && xStreamBufferBytesAvailable(download.buffer) > kPrebufferBytes) {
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
            for (size_t sent = 0; sent < static_cast<size_t>(*size) && !download.cancelled;) {
                sent += xStreamBufferSend(download.buffer, chunk.data() + sent, *size - sent,
                                          pdMS_TO_TICKS(200));
            }
            received += *size;
            offset += *size;
        }
        if (http) {
            http->Close();
        }
        if (ended || download.cancelled) {
            break;
        }
        // Long pauses make servers drop the connection; carry on from the same byte.
        if (++reconnects > kMaxReconnects) {
            download.failed = true;
            break;
        }
        ESP_LOGW(TAG, "Reconnecting at byte %u", static_cast<unsigned>(offset));
        vTaskDelay(pdMS_TO_TICKS(500 * reconnects));
    }
}

void MusicPlayer::DownloadStation(Download& download) {
    std::vector<char> chunk(4096);
    std::string url = download.url;
    uint32_t next = 0;  // Sequence number of the next segment to fetch
    int failures = 0;
    while (!download.cancelled && failures <= kMaxReconnects) {
        auto http = music::OpenUrl(url);
        if (!http) {
            failures++;
            vTaskDelay(pdMS_TO_TICKS(500 * failures));
            continue;
        }
        const auto playlist = music::ParseHls(http->ReadAll(), url);
        music::Recycle(std::move(http), url);
        if (!playlist.variant.empty()) {
            url = playlist.variant;
            continue;
        }
        bool fetched = false;
        for (size_t i = 0; i < playlist.segments.size() && !download.cancelled; i++) {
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
            while (!download.cancelled) {
                auto size = http->Read(chunk.data(), chunk.size());
                if (!size || *size <= 0) {
                    whole = size && *size == 0;
                    break;
                }
                for (size_t sent = 0; sent < static_cast<size_t>(*size) && !download.cancelled;) {
                    sent += xStreamBufferSend(download.buffer, chunk.data() + sent, *size - sent,
                                              pdMS_TO_TICKS(200));
                }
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
    download.failed = !download.cancelled;
}

bool MusicPlayer::PlayTrack(const MusicTrack& track, uint32_t generation) {
    auto download = std::make_shared<Download>();
    download->url = track.url;
    download->data = track.data;
    download->size = track.size;
    download->live = track.live;
    download->player = this;
    download->buffer = xStreamBufferCreateWithCaps(kBufferBytes, 1, MALLOC_CAP_SPIRAM);
    if (download->buffer == nullptr) {
        return false;
    }
    auto* holder = new std::shared_ptr<Download>(download);
    if (xTaskCreateWithCaps(DownloadTask, "music_http", 10 * 1024, holder, 3, nullptr,
                            MALLOC_CAP_SPIRAM) != pdPASS) {
        delete holder;
        return false;
    }

    esp_audio_simple_dec_cfg_t config = {};
    // Stored songs may be Opus, which sounds acceptable at a third of the MP3 bit rate.
    const bool opus = track.data != nullptr && track.size > 4 && memcmp(track.data, "OggS", 4) == 0;
    config.dec_type = track.live ? ESP_AUDIO_SIMPLE_DEC_TYPE_AAC
                      : opus     ? ESP_AUDIO_SIMPLE_DEC_TYPE_OGG
                                 : ESP_AUDIO_SIMPLE_DEC_TYPE_MP3;
    esp_audio_simple_dec_handle_t decoder = nullptr;
    esp_audio_simple_dec_open(&config, &decoder);

    auto& app = Application::GetInstance();
    const int output_rate = Board::GetInstance().GetAudioCodec()->output_sample_rate();
    const size_t block = output_rate * 60 / 1000;
    esp_ae_rate_cvt_handle_t resampler = nullptr;
    uint32_t resampler_rate = 0;
    std::vector<uint8_t> input(4096);
    std::vector<uint8_t> decoded(8192);
    std::vector<int16_t> mono;
    std::vector<int16_t> pending;
    bool audible = false;
    bool buffering = true;
    size_t enough = kFirstBufferBytes;
    bool ok = decoder != nullptr;
    bool ended = false;

    while (ok && !ended && generation == generation_) {
        if (!MayPlay()) {
            audible = false;
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        if (buffering && !download->finished &&
            xStreamBufferBytesAvailable(download->buffer) < enough) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        buffering = false;
        if (!audible) {
            audible = true;
            app.Schedule([text = track.title + " - " + track.artist]() {
                auto& board = Board::GetInstance();
                board.SetPowerSaveLevel(PowerSaveLevel::PERFORMANCE);
                if (Application::GetInstance().GetDeviceState() == kDeviceStateIdle) {
                    board.GetDisplay()->SetEmotion("happy");
                    board.GetDisplay()->SetChatMessage("assistant", text.c_str());
                }
            });
        }

        const size_t size =
            xStreamBufferReceive(download->buffer, input.data(), input.size(), pdMS_TO_TICKS(100));
        if (size == 0) {
            if (download->finished && xStreamBufferIsEmpty(download->buffer)) {
                ok = !download->failed;
                ended = true;
            } else {
                buffering = true;
                if (heard_ms_ > 0) {
                    enough = kPrebufferBytes;
                    ESP_LOGW(TAG, "Stream ran dry after %lu ms", heard_ms_);
                }
            }
            continue;
        }

        esp_audio_simple_dec_raw_t raw = {};
        raw.buffer = input.data();
        raw.len = size;
        while (raw.len > 0 && generation == generation_) {
            esp_audio_simple_dec_out_t frame = {};
            frame.buffer = decoded.data();
            frame.len = decoded.size();
            raw.consumed = 0;
            const auto result = esp_audio_simple_dec_process(decoder, &raw, &frame);
            if (result == ESP_AUDIO_ERR_BUFF_NOT_ENOUGH) {
                decoded.resize(frame.needed_size);
                continue;
            }
            if (result != ESP_AUDIO_ERR_OK) {
                ESP_LOGE(TAG, "Decode error %d", static_cast<int>(result));
                ok = false;
                break;
            }
            raw.buffer += raw.consumed;
            raw.len -= raw.consumed;
            if (frame.decoded_size == 0) {
                if (raw.consumed == 0) {
                    break;
                }
                continue;
            }

            esp_audio_simple_dec_info_t info = {};
            esp_audio_simple_dec_get_info(decoder, &info);
            if (info.channel == 0 || info.sample_rate == 0 || info.bits_per_sample != 16) {
                continue;
            }
            const auto* samples = reinterpret_cast<const int16_t*>(decoded.data());
            const size_t frames = frame.decoded_size / sizeof(int16_t) / info.channel;
            mono.resize(frames);
            for (size_t i = 0; i < frames; i++) {
                mono[i] =
                    info.channel == 1 ? samples[i] : (samples[2 * i] + samples[2 * i + 1]) / 2;
            }

            if (resampler_rate != info.sample_rate) {
                if (resampler != nullptr) {
                    esp_ae_rate_cvt_close(resampler);
                    resampler = nullptr;
                }
                resampler_rate = info.sample_rate;
                if (info.sample_rate != static_cast<uint32_t>(output_rate)) {
                    esp_ae_rate_cvt_cfg_t cvt = {};
                    cvt.src_rate = info.sample_rate;
                    cvt.dest_rate = output_rate;
                    cvt.channel = 1;
                    cvt.bits_per_sample = 16;
                    cvt.complexity = 2;
                    cvt.perf_type = ESP_AE_RATE_CVT_PERF_TYPE_SPEED;
                    esp_ae_rate_cvt_open(&cvt, &resampler);
                }
                ESP_LOGI(TAG, "%lu Hz, %u ch, %lu bit/s", info.sample_rate, info.channel,
                         info.bitrate);
            }
            if (resampler != nullptr) {
                uint32_t count = 0;
                esp_ae_rate_cvt_get_max_out_sample_num(resampler, frames, &count);
                const size_t old_size = pending.size();
                pending.resize(old_size + count);
                esp_ae_rate_cvt_process(resampler, mono.data(), frames, pending.data() + old_size,
                                        &count);
                pending.resize(old_size + count);
            } else {
                pending.insert(pending.end(), mono.begin(), mono.end());
            }

            while (pending.size() >= block && generation == generation_) {
                if (!MayPlay()) {
                    audible = false;
                    vTaskDelay(pdMS_TO_TICKS(50));
                    continue;
                }
                std::vector<int16_t> pcm(pending.begin(), pending.begin() + block);
                if (app.GetAudioService().PushPcm(std::move(pcm))) {
                    pending.erase(pending.begin(), pending.begin() + block);
                    heard_ms_ += 60;
                    if (const uint32_t asked = requested_ms_.exchange(0); asked != 0) {
                        ESP_LOGI(TAG, "First sound after %lu ms", NowMs() - asked);
                    }
                }
            }
        }
    }

    download->cancelled = true;
    if (resampler != nullptr) {
        esp_ae_rate_cvt_close(resampler);
    }
    if (decoder != nullptr) {
        esp_audio_simple_dec_close(decoder);
    }
    return ok && ended;
}
