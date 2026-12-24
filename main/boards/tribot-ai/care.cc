#include "care.h"

#include <esp_log.h>
#include <cJSON.h>
#include <algorithm>
#include <ctime>

#include "application.h"
#include "assets/lang_config.h"
#include "care_knowledge.h"
#include "care_safety.h"
#include "cjson_utils.h"
#include "mcp_server.h"
#include "music/music_player.h"
#include "music/user_store.h"
#include "tribot_display.h"

#define TAG "Care"

namespace {
constexpr int kHelpSeconds = 10 * 60;
constexpr uint32_t kTenderMs = 10 * 60 * 1000;

constexpr const char* kHumours[] = {"off", "light", "full"};

struct Style {
    const char* name;
    const char* manner;
};
constexpr Style kStyles[] = {
    {"friendly", "thân thiện, gần gũi như một người bạn"},
    {"calm", "điềm tĩnh, nói chậm, câu ngắn, giọng nhẹ"},
    {"humorous", "hài hước, tinh nghịch, nhưng không đùa khi người dùng đang buồn"},
    {"professional", "nghiêm túc, đi thẳng vào việc"},
    {"study", "bạn học: gợi ý từng bước, đặt câu hỏi, khen nỗ lực"},
    {"quiet", "ít nói: trả lời một câu, không hỏi lại"},
};

const Style* FindStyle(const std::string& name) {
    const auto it = std::find_if(std::begin(kStyles), std::end(kStyles),
                                 [&](const Style& s) { return name == s.name; });
    return it == std::end(kStyles) ? nullptr : it;
}

int64_t Now() { return static_cast<int64_t>(time(nullptr)); }

std::string Status(const char* status) { return std::string("{\"status\":\"") + status + "\"}"; }

std::string Print(const cJSON* root) {
    CJsonStringUniquePtr text(cJSON_PrintUnformatted(root));
    return text ? text.get() : "{}";
}

std::string Date(int64_t when) {
    const time_t value = static_cast<time_t>(when);
    struct tm parts;
    gmtime_r(&value, &parts);  // The firmware clock already holds local time
    char text[24];
    strftime(text, sizeof(text), "%d/%m/%Y", &parts);
    return text;
}

std::string Describe(const std::vector<UserMemory::Entry>& entries) {
    CJsonUniquePtr root(cJSON_CreateArray());
    for (const auto& e : entries) {
        cJSON* item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "id", e.id);
        if (!e.who.empty()) {
            cJSON_AddStringToObject(item, "who", e.who.c_str());
        }
        cJSON_AddStringToObject(item, "topic", e.topic.c_str());
        cJSON_AddStringToObject(item, "text", e.text.c_str());
        cJSON_AddBoolToObject(item, "certain", e.confidence >= 70);
        cJSON_AddStringToObject(item, "date", Date(e.updated).c_str());
        cJSON_AddItemToArray(root.get(), item);
    }
    return Print(root.get());
}
}  // namespace

void Care::Start() {
    memory_.Load(user_store::Load("memory"));
    journal_.Load(user_store::Load("journal"));
    RegisterMemoryTools();
    RegisterCareTools();
}

void Care::RegisterMemoryTools() {
    auto& mcp = McpServer::GetInstance();
    const auto save = [this]() { return user_store::Save("memory", memory_.Save()); };
    mcp.AddTool(
        "self.memory.remember",
        "Remember something about the user on this device, for later conversations. Use it when "
        "they ask you to "
        "remember something, or plainly tell you a lasting preference, plan or fact about "
        "themselves. Never "
        "store passwords, codes, card or identity numbers.\n"
        "Args:\n"
        "  `topic`: What it is about, short, in Vietnamese, for example \"món ăn yêu thích\".\n"
        "  `text`: The fact itself.\n"
        "  `who`: The person it belongs to when it is not the owner, for example \"mẹ\".\n"
        "  `certain`: false when you are guessing.\n"
        "  `days`: Forget it after this many days, 0 for never. Give it for plans and passing "
        "things.",
        PropertyList({Property("topic", kPropertyTypeString), Property("text", kPropertyTypeString),
                      Property("who", kPropertyTypeString, std::string()),
                      Property("certain", kPropertyTypeBoolean, true),
                      Property("days", kPropertyTypeInteger, 0, 0, 3650)}),
        [this, save](const PropertyList& p) -> ReturnValue {
            const auto topic = p["topic"].value<std::string>();
            const auto text = p["text"].value<std::string>();
            if (!journal_.allowed() &&
                (care::IsHealthMatter(topic) || care::IsHealthMatter(text))) {
                return Status("needs_consent_for_health_matters");
            }
            switch (memory_.Remember(p["who"].value<std::string>(), topic, text,
                                     p["certain"].value<bool>(), p["days"].value<int>(), Now())) {
                case UserMemory::Result::kSensitive:
                    return Status("refused_sensitive");
                case UserMemory::Result::kEmpty:
                    return Status("nothing_to_remember");
                default:
                    return Status(save() ? "remembered" : "storage_failed");
            }
        });
    mcp.AddTool("self.memory.recall",
                "Look up what the user told you before. Call it before answering a question about "
                "the user, their "
                "family, preferences or plans. An empty list means you do not know; say so.\n"
                "Args:\n  `question`: Key words in Vietnamese. Empty lists everything.",
                PropertyList({Property("question", kPropertyTypeString, std::string())}),
                [this](const PropertyList& p) -> ReturnValue {
                    const auto question = p["question"].value<std::string>();
                    return Describe(question.empty() ? memory_.List(Now())
                                                     : memory_.Recall(question, Now()));
                });
    mcp.AddTool("self.memory.forget",
                "Erase one memory. Get its `id` from self.memory.recall first.",
                PropertyList({Property("id", kPropertyTypeInteger)}),
                [this, save](const PropertyList& p) -> ReturnValue {
                    return Status(!memory_.Forget(p["id"].value<int>()) ? "not_found"
                                  : save()                              ? "erased"
                                                                        : "storage_failed");
                });
    mcp.AddTool("self.memory.forget_everything",
                "Erase all memories. Only after the user confirmed it.", PropertyList(),
                [this, save](const PropertyList&) -> ReturnValue {
                    memory_.Clear();
                    return Status(save() ? "erased" : "storage_failed");
                });
    mcp.AddUserOnlyTool("self.memory.export", "Get all memories as tab-separated text.",
                        PropertyList(),
                        [this](const PropertyList&) -> ToolResult { return memory_.Save(); });
}

void Care::RegisterCareTools() {
    auto& mcp = McpServer::GetInstance();
    const auto save = [this]() { return user_store::Save("journal", journal_.Save()); };
    mcp.AddTool(
        "self.care.start_exercise",
        "Start a guided exercise on the robot's screen when the user wants to relax or asks for "
        "it. Say in one "
        "short sentence that it begins; the robot then ends the chat and guides them by itself.\n"
        "Args:\n  `kind`: `breathing` (slow breathing) or `grounding` (five senses, 5-4-3-2-1).\n"
        "  `minutes`: Length of the breathing exercise.",
        PropertyList({Property("kind", kPropertyTypeString),
                      Property("minutes", kPropertyTypeInteger, 5, 1, 15)}),
        [this](const PropertyList& p) -> ReturnValue {
            const auto kind = p["kind"].value<std::string>();
            if (kind != "breathing" && kind != "grounding") {
                return Status("unknown_exercise");
            }
            Begin(kind == "grounding" ? GuidedExercise::Kind::kGrounding
                                      : GuidedExercise::Kind::kBreathing,
                  p["minutes"].value<int>());
            return Status("starts_after_your_reply");
        });
    mcp.AddTool("self.care.get_guidance",
                "Get checked self-help advice with its source, for stress, sleep, worry and low "
                "mood. Use it instead of "
                "your own knowledge when the user asks for advice on these. First find out whether "
                "they want advice or "
                "just want to be heard; if they want to be heard, listen and do not call this.\n"
                "Args:\n  `topic`: " +
                    care::GuidanceTopics() + ".",
                PropertyList({Property("topic", kPropertyTypeString)}),
                [](const PropertyList& p) -> ReturnValue {
                    return care::Guidance(p["topic"].value<std::string>());
                });
    mcp.AddTool("self.care.get_help_numbers",
                "Call this at once when the user speaks of suicide, self-harm, harming others or "
                "being in danger. Say "
                "the numbers, stay kind, ask whether they are safe now and whether somebody can be "
                "with them. Do not "
                "judge, diagnose or promise secrecy.",
                PropertyList(), [this](const PropertyList&) -> ReturnValue {
                    help_ticks_ = kHelpSeconds;
                    display_->BeTender(kTenderMs);
                    return std::string(care::kHelpSpoken);
                });
    mcp.AddTool("self.journal.set_consent",
                "Turn the mood journal on or off. Off is the default. Turn it on only after the "
                "user clearly agreed that "
                "their mood and health matters are stored on this robot. Turning it off erases the "
                "journal.",
                PropertyList({Property("allowed", kPropertyTypeBoolean)}),
                [this, save](const PropertyList& p) -> ReturnValue {
                    journal_.Allow(p["allowed"].value<bool>());
                    return Status(!save()              ? "storage_failed"
                                  : journal_.allowed() ? "on"
                                                       : "off_and_erased");
                });
    mcp.AddTool("self.journal.add",
                "Write down the mood the user told you, in the journal. Never guess it.\n"
                "Args:\n  `mood`: 1 very bad to 5 very good.\n  `note`: Their reason in a few "
                "words, or empty.\n"
                "  `id`: Give the id of an entry to correct it, 0 for a new one.",
                PropertyList({Property("mood", kPropertyTypeInteger, 1, 5),
                              Property("note", kPropertyTypeString, std::string()),
                              Property("id", kPropertyTypeInteger, 0, 0, 1000000)}),
                [this, save](const PropertyList& p) -> ReturnValue {
                    if (!journal_.allowed()) {
                        return Status("needs_consent");
                    }
                    const auto note = p["note"].value<std::string>();
                    const int id = p["id"].value<int>();
                    const bool ok = id > 0 ? journal_.Edit(id, p["mood"].value<int>(), note)
                                           : journal_.Add(p["mood"].value<int>(), note, Now()) > 0;
                    return Status(!ok ? "not_found" : save() ? "saved" : "storage_failed");
                });
    mcp.AddTool("self.journal.list",
                "Read the mood journal, oldest first. It is a diary and shows no illness.",
                PropertyList(), [this](const PropertyList&) -> ReturnValue {
                    if (!journal_.allowed()) {
                        return Status("needs_consent");
                    }
                    CJsonUniquePtr root(cJSON_CreateArray());
                    const auto& all = journal_.entries();
                    for (size_t i = all.size() > 20 ? all.size() - 20 : 0; i < all.size(); i++) {
                        cJSON* item = cJSON_CreateObject();
                        cJSON_AddNumberToObject(item, "id", all[i].id);
                        cJSON_AddStringToObject(item, "date", Date(all[i].time).c_str());
                        cJSON_AddNumberToObject(item, "mood", all[i].mood);
                        cJSON_AddStringToObject(item, "note", all[i].note.c_str());
                        cJSON_AddItemToArray(root.get(), item);
                    }
                    return Print(root.get());
                });
    mcp.AddTool("self.journal.erase",
                "Erase one journal entry by `id`, or all with 0. Ask before erasing all.",
                PropertyList({Property("id", kPropertyTypeInteger, 0, 1000000)}),
                [this, save](const PropertyList& p) -> ReturnValue {
                    const int id = p["id"].value<int>();
                    if (id == 0) {
                        journal_.Clear();
                    } else if (!journal_.Remove(id)) {
                        return Status("not_found");
                    }
                    return Status(save() ? "erased" : "storage_failed");
                });
    mcp.AddUserOnlyTool("self.journal.export", "Get the mood journal as tab-separated text.",
                        PropertyList(),
                        [this](const PropertyList&) -> ToolResult { return journal_.Save(); });
    mcp.AddTool("self.care.get_privacy",
                "What is stored and what leaves the robot. Use it for questions about privacy.",
                PropertyList(), [this](const PropertyList&) -> ReturnValue {
                    return std::string(
                               "Giọng nói và nội dung trò chuyện được gửi lên máy chủ trợ lý để "
                               "nhận dạng và trả lời. "
                               "Robot không lưu âm thanh và không phân tích cảm xúc từ giọng nói. "
                               "Sở thích nhạc, ghi "
                               "nhớ và nhật ký tâm trạng nằm trong robot; mục nào được hỏi tới thì "
                               "gửi cho trợ lý để "
                               "trả lời. Nhật ký tâm trạng đang ") +
                           (journal_.allowed() ? "bật." : "tắt.") +
                           " Có thể xem, sửa hoặc xóa bằng lời nói.";
                });

    const std::string stored = user_store::Load("style");
    const Style* style = FindStyle(stored);
    std::string styles;
    for (const auto& s : kStyles) {
        styles += std::string(styles.empty() ? "" : ", ") + "`" + s.name + "`";
    }
    mcp.AddTool(
        "self.companion.set_style",
        std::string("The user chose this manner of talking for you: ") +
            (style != nullptr ? style : kStyles)->manner +
            ". Keep to it. Call this tool when they ask for another one.\nArgs:\n  `style`: " +
            styles + ".",
        PropertyList({Property("style", kPropertyTypeString)}),
        [](const PropertyList& p) -> ReturnValue {
            const auto name = p["style"].value<std::string>();
            const Style* chosen = FindStyle(name);
            if (chosen == nullptr) {
                return Status("unknown_style");
            }
            user_store::Save("style", name);
            return std::string("From now on: ") + chosen->manner;
        });

    const auto set_humour = [this](const std::string& name) {
        const auto it = std::find(std::begin(kHumours), std::end(kHumours), name);
        if (it == std::end(kHumours)) {
            return false;
        }
        display_->SetHumour(static_cast<Humour>(it - std::begin(kHumours)));
        return true;
    };
    set_humour(user_store::Load("humour"));
    mcp.AddTool("self.companion.set_humour",
                "Choose how much the robot's face may joke, when the user asks for it. Jokes stop "
                "by themselves while "
                "the user is sad or stressed.\nArgs:\n  `level`: `off`, `light` or `full`.",
                PropertyList({Property("level", kPropertyTypeString)}),
                [set_humour](const PropertyList& p) -> ReturnValue {
                    const auto name = p["level"].value<std::string>();
                    return Status(!set_humour(name)                  ? "unknown_level"
                                  : user_store::Save("humour", name) ? "saved"
                                                                     : "storage_failed");
                });
    mcp.AddTool("self.companion.act",
                "Make the robot's face act something out for a few seconds, when it fits the "
                "conversation or the user "
                "asks for it. Never to tease somebody who is sad.\n"
                "Args:\n  `what`: `greet`, `goodbye`, `celebrate`, `encourage`, `loving`, "
                "`laughing`, `music`, `sleepy`.",
                PropertyList({Property("what", kPropertyTypeString)}),
                [this](const PropertyList& p) -> ReturnValue {
                    static constexpr const char* kActs[] = {"greet",     "goodbye", "celebrate",
                                                            "encourage", "loving",  "laughing",
                                                            "music",     "sleepy"};
                    const auto what = p["what"].value<std::string>();
                    const auto it = std::find(std::begin(kActs), std::end(kActs), what);
                    if (it == std::end(kActs)) {
                        return Status("unknown_act");
                    }
                    display_->Announce(*it, 6000);
                    return Status("shown");
                });
}

void Care::Begin(GuidedExercise::Kind kind, int minutes) {
    MusicPlayer::GetInstance().Stop();
    exercise_.Start(kind, minutes);
    waiting_ticks_ = 0;
}

bool Care::OnUserSpeech(const std::string& text) {
    if (care::SoundsLow(text)) {
        display_->BeTender(kTenderMs);
    }
    if (care::SpeaksOfDanger(text)) {
        // The sentence itself is neither logged nor stored.
        ESP_LOGW(TAG, "Showing help numbers");
        help_ticks_ = kHelpSeconds;
        exercise_.Stop();
        MusicPlayer::GetInstance().Stop();
        display_->ShowNotification("Nguy hiểm: gọi 115", 60000);
        return true;
    }
    switch (care::ParseRequest(text)) {
        case care::Request::kBreathing:
            Begin(GuidedExercise::Kind::kBreathing, 5);
            return true;
        case care::Request::kGrounding:
            Begin(GuidedExercise::Kind::kGrounding, 0);
            return true;
        case care::Request::kStop:
            return Dismiss();
        default:
            return false;
    }
}

bool Care::Dismiss() {
    if (!exercise_.active()) {
        return false;
    }
    exercise_.Stop();
    display_->SetChatMessage("system", "");
    display_->SetEmotion("neutral");
    display_->Announce("neutral", 1);
    return true;
}

bool Care::Tick() {
    auto& app = Application::GetInstance();
    const bool idle = app.GetDeviceState() == kDeviceStateIdle;
    if (exercise_.active()) {
        if (!idle) {
            // Let the assistant finish its sentence, then take over from it.
            waiting_ticks_++;
            if (waiting_ticks_ >= 4 && app.GetDeviceState() == kDeviceStateListening &&
                app.GetAudioService().IsPlaybackIdle()) {
                app.EndConversation();
            }
            return true;
        }
        const auto step = exercise_.Tick();
        if (!step.text.empty()) {
            display_->SetEmotion(step.ended ? "happy" : "relaxed");
            display_->Announce(step.ended              ? "encourage"
                               : exercise_.breathing() ? "breathe"
                                                       : "breathe_rest",
                               12000);
            display_->SetChatMessage("system", step.text.c_str());
        }
        if (step.cue) {
            app.PlaySound(Lang::Sounds::OGG_POPUP);
        }
        return true;
    }
    waiting_ticks_ = 0;
    if (help_ticks_ > 0) {
        help_ticks_--;
        if (idle && help_ticks_ % 15 == 0) {
            display_->SetChatMessage("system", help_ticks_ > 0 ? care::kHelpScreen : "");
        }
        return idle;
    }
    return false;
}
