// What people ask of MusicPlayer: the assistant's tools, spoken sentences, and the list on screen.
#include "music_player.h"

#include <esp_log.h>
#include <esp_random.h>

#include <algorithm>
#include <ctime>

#include "application.h"
#include "board.h"
#include "catalog_provider.h"
#include "display.h"
#include "mcp_server.h"
#include "music_intent.h"
#include "music_util.h"
#include "settings.h"
#include "user_store.h"

#define TAG "MusicPlayer"

using music::Json;

namespace {
constexpr uint64_t kMenuUs = 60 * 1000 * 1000;  // The list leaves the screen after this
}  // namespace

void MusicPlayer::RegisterTools() {
    StartTask();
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
        "Search online for a song and play the whole track on this device. This is the only way "
        "to play music here; use it whenever the user asks for a song, an artist or a kind of "
        "music, in any language (Vietnamese: mở nhạc, phát bài, nghe bài).\n"
        "Args:\n"
        "  `song`: Song title exactly as the user said it, with Vietnamese diacritics; correct "
        "an obvious speech recognition error. Empty to play songs by the artist. Add words such "
        "as remix or cover only if the user asked for them.\n"
        "  `artist`: Artist name, empty if the user named none; never guess it. To mix (trộn) "
        "the stored songs of several artists, give their names separated by commas and leave "
        "`song` empty.\n"
        "  `newest`: true for the artist's latest song.\n"
        "Return: `status` is one of\n"
        "  `playing`: answer in one very short sentence; music starts after you finish "
        "speaking.\n"
        "  `ambiguous`: ask which of `options` is meant, then call again with that artist.\n"
        "  `not_available`: no free and licensed source streams it. Say so honestly in one "
        "sentence and offer Vietnamese music radio (self.music.play_collection). If the title "
        "looks misheard, ask for it again. Never start something else unasked and never pretend "
        "that it is playing.\n"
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
        "nhạc, có bài gì), `favorites` (bài tôi thích), `last` (bài lúc nãy), `yesterday` (bài "
        "hôm qua), `radio` (live Vietnamese music radio VOV3: nhạc Việt, nhạc trẻ, mở đài), "
        "`trending` (international chart of the week), `surprise` (tự chọn nhạc), or for an "
        "occasion that the user mentioned `focus`, `sleep`, `workout`, `happy`, `sad` or "
        "`relax`. Do not guess the user's mood; ask.\n"
        "Return: `playing` as for self.music.play, or `nothing_yet` when nothing has been "
        "learned so far.",
        PropertyList({Property("kind", kPropertyTypeString)}),
        [this](const PropertyList& properties) -> ReturnValue {
            return PlayCollection(properties["kind"].value<std::string>());
        });
    mcp.AddTool(
        "self.music.rate",
        "Remember that the user likes or dislikes the current song. Disliked songs are not "
        "chosen again.",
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
                "Control the music. Music is silent during a conversation and carries on by "
                "itself afterwards, so call this for every such request.\n"
                "Args:\n"
                "  `action`: `pause` (tạm dừng), `resume` (tiếp tục), `stop` (dừng, tắt nhạc), "
                "`next` (bài tiếp theo, chuyển bài) or `previous` (bài trước).",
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

void MusicPlayer::OnUserSpeech(const std::string& text) {
    menu_answers_ = false;
    if (AnswerMenu(text) || PlayMentioned(text) || StartFromList(text) || ObeyRequest(text)) {
        return;
    }
    ObeyCommand(text);
}

bool MusicPlayer::AnswerMenu(const std::string& text) {
    using Kind = music::Menu::Choice::Kind;
    if (!menu_open_) {
        return false;
    }
    const auto choice = menu_->Choose(text);
    switch (choice.kind) {
        case Kind::kPlay:
            PlayChoice(choice, EndChat::kNow);
            return true;
        case Kind::kPage:
            menu_answers_ = true;
            ShowMenuPage();
            return true;
        case Kind::kClose:
            CloseMenu();
            return false;
        case Kind::kNone:
            return false;
    }
    return false;
}

bool MusicPlayer::PlayMentioned(const std::string& text) {
    std::vector<MusicTrack> tracks;
    for (auto& provider : providers_) {
        provider->FindMentioned(text, tracks);
        if (!tracks.empty()) {
            search_id_++;
            ESP_LOGI(TAG, "Request understood: %s", tracks.front().title.c_str());
            Start(std::move(tracks), EndChat::kNow);
            return true;
        }
    }
    return false;
}

bool MusicPlayer::StartFromList(const std::string& text) {
    if (!LoadMenu()) {
        return false;
    }
    if (const auto mix = menu_->Mix(text); mix.kind == music::Menu::Choice::Kind::kPlay) {
        PlayChoice(mix, EndChat::kNow);
        return true;
    }
    if (!music::WantsMenu(text) || !OpenMenu()) {
        return false;
    }
    menu_answers_ = true;
    ESP_LOGI(TAG, "List shown, %u entries", static_cast<unsigned>(menu_->items().size()));
    return true;
}

bool MusicPlayer::ObeyRequest(const std::string& text) {
    std::vector<MusicTrack> tracks;
    // Whatever needs no search and no answer starts here. The rest is for the assistant, which also
    // understands wordings that the rules do not.
    using Kind = music::Intent::Kind;
    const auto intent = music::ParseIntent(text);
    const char* collection = nullptr;
    switch (intent.kind) {
        case Kind::kLike:
            Judge(1);
            return true;
        case Kind::kDislike:
            Judge(-1);
            return true;
        case Kind::kForget:
            taste_.Clear();
            SaveTaste();
            Board::GetInstance().GetDisplay()->ShowNotification("Đã xóa lịch sử nghe nhạc", 5000);
            ESP_LOGI(TAG, "Listening history erased");
            return true;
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
        return true;
    }
    return false;
}

void MusicPlayer::ObeyCommand(const std::string& text) {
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
