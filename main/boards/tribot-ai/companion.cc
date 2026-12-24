#include "companion.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <cJSON.h>
#include <algorithm>
#include <ctime>

#include "application.h"
#include "assets/lang_config.h"
#include "cjson_utils.h"
#include "mcp_server.h"
#include "music/music_match.h"
#include "music/music_player.h"
#include "resource_monitor.h"
#include "settings.h"
#include "tribot_display.h"
#include "weather.h"

#define TAG "Companion"

namespace {
constexpr int64_t kClockValidAfter = 1735689600;  // 2025-01-01, the clock is unset before that
constexpr int kRingEveryTicks = 3;
constexpr int kSpeakAfterTicks = 10;
constexpr int kRingForTicks = 60;

int64_t Now() { return static_cast<int64_t>(time(nullptr)); }
bool ClockIsSet(int64_t now) { return now > kClockValidAfter; }

std::string Print(const cJSON* root) {
    CJsonStringUniquePtr text(cJSON_PrintUnformatted(root));
    return text ? text.get() : "{}";
}

std::string Status(const char* status) { return std::string("{\"status\":\"") + status + "\"}"; }

std::string ClockText(int64_t when, const char* format) {
    const time_t value = static_cast<time_t>(when);
    struct tm parts;
    gmtime_r(&value, &parts);  // The firmware clock already holds local time
    char text[32];
    strftime(text, sizeof(text), format, &parts);
    return text;
}
}  // namespace

void Companion::Start() {
    RegisterTools();
    care_.Start();
    esp_timer_handle_t timer = nullptr;
    esp_timer_create_args_t args = {};
    args.callback = [](void* arg) {
        Application::GetInstance().Schedule(
            [self = static_cast<Companion*>(arg)]() { self->Tick(); });
    };
    args.arg = this;
    args.name = "companion";
    args.skip_unhandled_events = true;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 1000 * 1000));
}

void Companion::RegisterTools() {
    auto& mcp = McpServer::GetInstance();
    mcp.AddUserOnlyTool(
        "self.system.get_animation", "Frames and drawing time of the mascot since the last call.",
        PropertyList(),
        [this](const PropertyList&) -> ToolResult { return display_->DescribeAnimation(); });
    mcp.AddUserOnlyTool("self.system.get_resources",
                        "Load of each core since the last call, memory and stacks.", PropertyList(),
                        [](const PropertyList&) -> ToolResult { return DescribeResources(); });
    mcp.AddTool(
        "self.reminder.add",
        "Set a reminder, alarm or countdown on the robot. It rings and speaks at the right time, "
        "even "
        "without a conversation (nhắc tôi, báo thức, hẹn giờ). Give either `minutes` or `time`.\n"
        "Args:\n"
        "  `text`: What to remind of, short, in the user's language.\n"
        "  `minutes`: Minutes from now, for example 10 for \"10 phút nữa\". 0 to use `time`.\n"
        "  `time`: 24-hour clock \"HH:MM\" for the next time it is that hour, for example "
        "\"06:30\".\n"
        "  `daily`: true to repeat every day at that time.",
        PropertyList({Property("text", kPropertyTypeString),
                      Property("minutes", kPropertyTypeInteger, 0, 0, 7 * 24 * 60),
                      Property("time", kPropertyTypeString, std::string()),
                      Property("daily", kPropertyTypeBoolean, false)}),
        [this](const PropertyList& properties) -> ReturnValue {
            const int64_t now = Now();
            if (!ClockIsSet(now)) {
                return Status("clock_not_set");
            }
            Load(now);
            const int id = reminders_.Add(
                now, properties["minutes"].value<int>(), properties["time"].value<std::string>(),
                properties["daily"].value<bool>(), properties["text"].value<std::string>());
            if (id == 0) {
                return Status("invalid_time_or_list_full");
            }
            SaveReminders();
            return ListReminders(now);
        });
    mcp.AddTool("self.reminder.list", "List the reminders and alarms, with the current time.",
                PropertyList(),
                [this](const PropertyList&) -> ReturnValue { return ListReminders(Now()); });
    mcp.AddTool("self.reminder.cancel",
                "Delete a reminder or alarm. Get its `id` from self.reminder.list first.",
                PropertyList({Property("id", kPropertyTypeInteger)}),
                [this](const PropertyList& properties) -> ReturnValue {
                    if (!reminders_.Cancel(properties["id"].value<int>())) {
                        return Status("not_found");
                    }
                    SaveReminders();
                    return ListReminders(Now());
                });
    mcp.AddTool("self.focus.start",
                "Start a study or work session (Pomodoro, học bài, tập trung). The robot shows the "
                "time left and "
                "announces every break.\n"
                "Args:\n  `minutes`: Length of one round.\n  `rest`: Break in minutes.\n  "
                "`rounds`: Number of rounds.",
                PropertyList({Property("minutes", kPropertyTypeInteger, 25, 1, 180),
                              Property("rest", kPropertyTypeInteger, 5, 1, 60),
                              Property("rounds", kPropertyTypeInteger, 1, 1, 8)}),
                [this](const PropertyList& properties) -> ReturnValue {
                    focus_minutes_ = properties["minutes"].value<int>();
                    break_minutes_ = properties["rest"].value<int>();
                    rounds_left_ = properties["rounds"].value<int>();
                    resting_ = false;
                    phase_end_ = Now() + focus_minutes_ * 60;
                    return DescribeFocus(Now());
                });
    mcp.AddTool("self.focus.stop", "End the study or work session.", PropertyList(),
                [this](const PropertyList&) -> ReturnValue {
                    phase_end_ = 0;
                    return Status("stopped");
                });
    mcp.AddTool("self.focus.get_status", "Get the time left in the study or work session.",
                PropertyList(),
                [this](const PropertyList&) -> ReturnValue { return DescribeFocus(Now()); });
    mcp.AddTool(
        "self.weather.get",
        "Get the real weather now, today and tomorrow. Always use this for questions about "
        "weather, rain or "
        "what to wear.\n"
        "Args:\n  `city`: City name; empty for the user's usual city, which the robot remembers.",
        PropertyList({Property("city", kPropertyTypeString, std::string())}),
        [](const PropertyList& properties) -> ReturnValue {
            return GetWeather(properties["city"].value<std::string>());
        });
    mcp.AddTool("self.companion.get_feelings",
                "Get your own feelings as a robot: mood, friendship level with the user and days "
                "together. Use it "
                "when the user asks how you are or about your friendship. Never make the user feel "
                "guilty for being away.",
                PropertyList(),
                [this](const PropertyList&) -> ReturnValue { return DescribeBond(Now()); });
}

void Companion::Load(int64_t now) {
    if (loaded_) {
        return;
    }
    loaded_ = true;
    Settings settings("companion", false);
    bond_.Restore({.points = settings.GetInt("points"),
                   .first_day = settings.GetInt("first_day"),
                   .last_day = settings.GetInt("last_day"),
                   .today = settings.GetInt("today")});

    std::vector<Reminder> items;
    CJsonUniquePtr root(cJSON_Parse(settings.GetString("reminders", "[]").c_str()));
    const cJSON* item = nullptr;
    cJSON_ArrayForEach (item, root.get()) {
        const cJSON* id = cJSON_GetArrayItem(item, 0);
        const cJSON* due = cJSON_GetArrayItem(item, 1);
        const cJSON* daily = cJSON_GetArrayItem(item, 2);
        const cJSON* text = cJSON_GetArrayItem(item, 3);
        if (cJSON_IsNumber(id) && cJSON_IsNumber(due) && cJSON_IsNumber(daily) &&
            cJSON_IsString(text)) {
            items.push_back({id->valueint, static_cast<int64_t>(due->valuedouble),
                             daily->valueint != 0, text->valuestring});
        }
    }
    reminders_.Restore(std::move(items));
    ESP_LOGI(TAG, "Clock %s, %u reminders, friendship %s (%ld points)",
             ClockText(now, "%d/%m/%Y %H:%M").c_str(),
             static_cast<unsigned>(reminders_.items().size()), bond_.level_name(),
             bond_.state().points);
}

void Companion::SaveReminders() {
    CJsonUniquePtr root(cJSON_CreateArray());
    for (const auto& reminder : reminders_.items()) {
        cJSON* item = cJSON_CreateArray();
        cJSON_AddItemToArray(item, cJSON_CreateNumber(reminder.id));
        cJSON_AddItemToArray(item, cJSON_CreateNumber(static_cast<double>(reminder.due)));
        cJSON_AddItemToArray(item, cJSON_CreateNumber(reminder.daily));
        cJSON_AddItemToArray(item, cJSON_CreateString(reminder.text.c_str()));
        cJSON_AddItemToArray(root.get(), item);
    }
    Settings("companion", true).SetString("reminders", Print(root.get()));
}

void Companion::SaveBond() {
    bond_dirty_ = false;
    Settings settings("companion", true);
    settings.SetInt("points", bond_.state().points);
    settings.SetInt("first_day", bond_.state().first_day);
    settings.SetInt("last_day", bond_.state().last_day);
    settings.SetInt("today", bond_.state().today);
}

bool Companion::OnUserSpeech(const std::string& text) {
    const bool handled = care_.OnUserSpeech(text);
    const std::string words = " " + music::Fold(text) + " ";
    const auto says = [&](const char* phrase) { return words.find(phrase) != std::string::npos; };
    if (says(" xin chao ") || says(" chao ban ") || says(" chao tribot ") || says(" hello ")) {
        display_->Announce("greet", 3000);
    } else if (says(" tam biet ") || says(" ngu ngon ") || says(" bye ")) {
        display_->Announce("goodbye", 5000);
    }
    const int64_t now = Now();
    if (!ClockIsSet(now)) {
        return handled;
    }
    Load(now);
    bond_dirty_ = true;
    if (bond_.OnTalk(now)) {
        SaveBond();
        display_->ShowNotification(std::string("Thân hơn: ") + bond_.level_name(), 5000);
    }
    return handled;
}

void Companion::Tick() {
    const bool care_has_screen = !ringing_ && care_.Tick();
    const int64_t now = Now();
    if (!ClockIsSet(now)) {
        return;
    }
    Load(now);
    if (ringing_) {
        TickAlarm();
        return;
    }
    // Wait for a conversation to end rather than ring into it.
    if (Application::GetInstance().GetDeviceState() != kDeviceStateIdle) {
        return;
    }
    if (const auto due = reminders_.TakeDue(now); !due.empty()) {
        SaveReminders();
        std::string text;
        for (const auto& reminder : due) {
            text += (text.empty() ? "" : ", ") + reminder.text;
        }
        Ring(text);
        return;
    }
    if (!care_has_screen) {
        TickFocus(now);
    }

    if (++ticks_ % 60 == 0) {
        switch (bond_.GetMood(now)) {
            case Bond::Mood::kHappy:
                display_->SetRestingEmotion("relaxed");
                break;
            default:
                display_->SetRestingEmotion("sleepy");
                break;
        }
        if (bond_dirty_ && ticks_ % 600 == 0) {
            SaveBond();
        }
    }
}

void Companion::TickFocus(int64_t now) {
    if (phase_end_ == 0) {
        return;
    }
    if (now < phase_end_) {
        const int left = static_cast<int>(phase_end_ - now);
        if (left % 15 == 0) {
            char text[48];
            snprintf(text, sizeof(text), "%s: %d:%02d", resting_ ? "Nghỉ" : "Tập trung", left / 60,
                     left % 60);
            display_->SetChatMessage("system", text);
        }
        return;
    }
    if (resting_) {
        resting_ = false;
        phase_end_ = now + focus_minutes_ * 60;
        Ring("hết giờ nghỉ, bắt đầu tập trung lại");
    } else if (--rounds_left_ > 0) {
        resting_ = true;
        phase_end_ = now + break_minutes_ * 60;
        Ring("xong một hiệp, nghỉ " + std::to_string(break_minutes_) + " phút");
    } else {
        phase_end_ = 0;
        Ring("hoàn thành buổi tập trung, giỏi lắm");
        display_->Announce("celebrate", 60000);
    }
}

void Companion::Ring(const std::string& text) {
    ESP_LOGI(TAG, "Ringing: %s", text.c_str());
    ringing_ = true;
    ring_ticks_ = 0;
    ring_text_ = text;
    MusicPlayer::GetInstance().Hold(true);
    display_->SetEmotion("surprised");
    display_->Announce("alarm", 60000);
    display_->SetChatMessage("system", text.c_str());
}

void Companion::TickAlarm() {
    auto& app = Application::GetInstance();
    if (app.GetDeviceState() != kDeviceStateIdle || ring_ticks_ >= kRingForTicks) {
        StopRinging();  // The user answered, or nobody is there
        return;
    }
    if (ring_ticks_ == kSpeakAfterTicks) {
        // Opens a conversation, so that the reminder is also spoken. If that fails it keeps
        // ringing.
        std::string spoken = "Đến giờ rồi, hãy nhắc tôi: " + ring_text_;
        std::replace_if(
            spoken.begin(), spoken.end(),
            [](char c) { return c == '"' || c == '\\' || static_cast<unsigned char>(c) < 0x20; },
            ' ');
        app.WakeWordInvoke(spoken);
    } else if (ring_ticks_ % kRingEveryTicks == 0) {
        app.PlaySound(Lang::Sounds::OGG_SUCCESS);
    }
    ring_ticks_++;
}

void Companion::StopRinging() {
    ringing_ = false;
    display_->Announce("neutral", 1);
    MusicPlayer::GetInstance().Hold(false);
}

bool Companion::Dismiss() {
    if (!ringing_) {
        return care_.Dismiss();
    }
    StopRinging();
    display_->SetEmotion("happy");
    display_->SetChatMessage("system", "");
    return true;
}

std::string Companion::ListReminders(int64_t now) const {
    CJsonUniquePtr root(cJSON_CreateObject());
    cJSON_AddStringToObject(root.get(), "now", ClockText(now, "%d/%m %H:%M").c_str());
    cJSON* list = cJSON_AddArrayToObject(root.get(), "reminders");
    for (const auto& reminder : reminders_.items()) {
        cJSON* item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "id", reminder.id);
        cJSON_AddStringToObject(item, "at", ClockText(reminder.due, "%d/%m %H:%M").c_str());
        cJSON_AddBoolToObject(item, "daily", reminder.daily);
        cJSON_AddStringToObject(item, "text", reminder.text.c_str());
        cJSON_AddItemToArray(list, item);
    }
    return Print(root.get());
}

std::string Companion::DescribeFocus(int64_t now) const {
    if (phase_end_ == 0) {
        return Status("not_running");
    }
    CJsonUniquePtr root(cJSON_CreateObject());
    cJSON_AddStringToObject(root.get(), "status", resting_ ? "resting" : "focusing");
    cJSON_AddNumberToObject(root.get(), "minutes_left",
                            static_cast<int>((phase_end_ - now + 59) / 60));
    cJSON_AddNumberToObject(root.get(), "rounds_left", rounds_left_);
    return Print(root.get());
}

std::string Companion::DescribeBond(int64_t now) const {
    static constexpr const char* kMoods[] = {"bình yên", "vui vì vừa được trò chuyện", "buồn ngủ"};
    CJsonUniquePtr root(cJSON_CreateObject());
    cJSON_AddStringToObject(root.get(), "mood", kMoods[static_cast<int>(bond_.GetMood(now))]);
    cJSON_AddStringToObject(root.get(), "friendship", bond_.level_name());
    cJSON_AddNumberToObject(root.get(), "level", bond_.level() + 1);
    cJSON_AddNumberToObject(root.get(), "days_together", bond_.DaysTogether(now));
    return Print(root.get());
}
