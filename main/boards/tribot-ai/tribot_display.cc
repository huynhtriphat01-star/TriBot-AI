#include "tribot_display.h"

#include <esp_random.h>
#include <algorithm>
#include <cmath>
#include <cstring>

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/idf_additions.h>

#include "application.h"
#include "assets.h"
#include "lvgl_font.h"
#include "lvgl_theme.h"
#include "music/music_player.h"
#include "settings.h"

#define TAG "TriBotDisplay"

LV_FONT_DECLARE(font_tribot_vi_14);
LV_FONT_DECLARE(BUILTIN_TEXT_FONT);

namespace {
constexpr int kFaceTop = 20;
constexpr int kFaceHeight = 84;
constexpr uint32_t kFrameMs = 50;
constexpr uint32_t kBlinkMs = 200;
constexpr uint32_t kSleepyAfterMs = 60 * 1000;
constexpr uint32_t kMascotFrameMs = 40;  // 25 frames per second at most
constexpr uint32_t kSlowFrameMs = 66;    // While nothing happens, or when the processor is too busy
constexpr uint32_t kRestingFrameMs = 100;
constexpr uint32_t kMusicFrameMs =
    100;  // Leaves the processor to the echo canceller, which hears the wake word
constexpr uint32_t kFreshEmotionMs = 6000;

int RandomBetween(int low, int high) {
    return low + static_cast<int>(esp_random() % (high - low + 1));
}

void Ease(float& value, float target, float rate) { value += (target - value) * rate; }

void FillRect(lv_layer_t* layer, int x, int y, int w, int h, int radius, lv_color_t color) {
    if (w <= 0 || h <= 0) {
        return;
    }
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;
    dsc.bg_opa = LV_OPA_COVER;
    dsc.radius = radius;
    lv_area_t area = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(layer, &dsc, &area);
}

void Arc(lv_layer_t* layer, int cx, int cy, int radius, int start, int end, int width,
         lv_color_t color) {
    lv_draw_arc_dsc_t dsc;
    lv_draw_arc_dsc_init(&dsc);
    dsc.color = color;
    dsc.width = width;
    dsc.center.x = cx;
    dsc.center.y = cy;
    dsc.radius = radius;
    dsc.start_angle = start;
    dsc.end_angle = end;
    dsc.rounded = 1;
    lv_draw_arc(layer, &dsc);
}

void Line(lv_layer_t* layer, float x1, float y1, float x2, float y2, int width, lv_color_t color) {
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = color;
    dsc.width = width;
    dsc.round_start = 1;
    dsc.round_end = 1;
    dsc.p1.x = static_cast<lv_value_precise_t>(x1);
    dsc.p1.y = static_cast<lv_value_precise_t>(y1);
    dsc.p2.x = static_cast<lv_value_precise_t>(x2);
    dsc.p2.y = static_cast<lv_value_precise_t>(y2);
    lv_draw_line(layer, &dsc);
}
}  // namespace

// Names follow the emotions sent by the XiaoZhi server; the last group is firmware icons.
const TriBotDisplay::Emotion TriBotDisplay::kEmotions[] = {
    {"neutral", {}},
    {"happy", {.smile = 0.8f, .happy_eyes = true}},
    {"laughing", {.smile = 1.0f, .mouth_open = 0.7f, .happy_eyes = true, .color = 0xFFD23C}},
    {"funny", {.smile = 1.0f, .mouth_open = 0.5f, .happy_eyes = true, .color = 0xFFD23C}},
    {"sad", {.eye_open = 0.75f, .brow = -0.8f, .smile = -0.7f, .color = 0x5A8CFF}},
    {"crying", {.eye_open = 0.6f, .brow = -1.0f, .smile = -1.0f, .tears = true, .color = 0x5A8CFF}},
    {"angry", {.eye_open = 0.8f, .brow = 1.0f, .smile = -0.6f, .color = 0xFF4632}},
    {"loving", {.smile = 0.9f, .hearts = true, .color = 0xFF5A96}},
    {"kissy", {.smile = 0.3f, .mouth_open = 0.35f, .hearts = true, .color = 0xFF5A96}},
    {"embarrassed",
     {.eye_open = 0.6f, .brow = -0.3f, .smile = 0.2f, .gaze_x = 5, .gaze_y = 4, .color = 0xFF96AA}},
    {"surprised", {.eye_open = 1.2f, .smile = 0.0f, .mouth_open = 0.9f}},
    {"shocked",
     {.eye_open = 1.25f, .eye_width = 1.1f, .smile = 0.0f, .mouth_open = 1.0f, .color = 0xFFFFFF}},
    {"thinking", {.eye_open = 0.8f, .smile = 0.0f, .gaze_x = 7, .gaze_y = -6, .color = 0xB48CFF}},
    {"confused",
     {.eye_open = 0.9f,
      .brow = -0.5f,
      .smile = -0.2f,
      .gaze_x = -6,
      .gaze_y = -3,
      .color = 0xB48CFF}},
    {"winking", {.smile = 0.8f, .wink = true}},
    {"cool", {.eye_open = 0.45f, .eye_width = 1.25f, .smile = 0.6f, .color = 0x3CF0A0}},
    {"confident", {.eye_open = 0.7f, .brow = 0.4f, .smile = 0.7f, .color = 0x3CF0A0}},
    {"relaxed", {.smile = 0.5f, .happy_eyes = true, .color = 0x3CF0A0}},
    {"delicious", {.smile = 1.0f, .mouth_open = 0.4f, .happy_eyes = true, .color = 0xFFA03C}},
    {"silly",
     {.eye_open = 1.1f, .smile = 1.0f, .mouth_open = 0.5f, .wink = true, .color = 0xFFD23C}},
    {"sleepy", {.eye_open = 0.2f, .smile = 0.1f, .color = 0x5078A0}},

    {"triangle_exclamation", {.eye_open = 0.8f, .brow = -0.6f, .smile = -0.6f, .color = 0xFFA03C}},
    {"cloud_slash", {.eye_open = 0.7f, .brow = -0.7f, .smile = -0.5f, .color = 0x5A8CFF}},
    {"gear", {.eye_open = 0.9f, .smile = 0.2f, .gaze_x = 6, .color = 0xB48CFF}},
    {"link", {.eye_open = 1.05f, .smile = 0.6f}},
    {"robot_2", {}},
    {"download", {.eye_open = 0.9f, .smile = 0.2f, .gaze_y = 7, .color = 0xB48CFF}},
};

void TriBotDisplay::SetupUI() {
    if (setup_ui_called_) {
        return;
    }
    LcdDisplay::SetupUI();
    resting_ = *FindPose("sleepy");

    // The face is designed for a dark screen; a theme chosen by voice still wins.
    if (Settings("display", false).GetString("theme").empty()) {
        SetTheme(LvglThemeManager::GetInstance().GetTheme("dark"));
    }
    SetTextFont(std::make_shared<LvglBuiltInFont>(&BUILTIN_TEXT_FONT));

    DisplayLockGuard lock(this);
    lv_obj_add_flag(emoji_box_, LV_OBJ_FLAG_HIDDEN);

    face_ = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(face_);
    lv_obj_set_size(face_, LV_HOR_RES, kFaceHeight);
    lv_obj_set_pos(face_, 0, kFaceTop);
    lv_obj_remove_flag(face_, LV_OBJ_FLAG_SCROLLABLE);
    // Directly above the background, below preview images, status and subtitles.
    lv_obj_move_to_index(face_, lv_obj_get_index(container_) + 1);
    lv_obj_add_event_cb(
        face_,
        [](lv_event_t* e) {
            auto self = static_cast<TriBotDisplay*>(lv_event_get_user_data(e));
            lv_area_t area;
            lv_obj_get_coords(self->face_, &area);
            self->Draw(lv_event_get_layer(e), area);
        },
        LV_EVENT_DRAW_MAIN, this);
    timer_ = lv_timer_create(
        [](lv_timer_t* timer) {
            static_cast<TriBotDisplay*>(lv_timer_get_user_data(timer))->Animate();
        },
        kFrameMs, this);
    frame_ms_ = kFrameMs;
}

bool TriBotDisplay::SetTextFont(std::shared_ptr<LvglFont> text_font) {
    if (text_font == nullptr || text_font->font() == nullptr) {
        return false;
    }
    auto vietnamese = std::make_shared<LvglBuiltInFont>(&font_tribot_vi_14);
    vietnamese->SetFallback(text_font->font());
    DisplayLockGuard lock(this);
    if (!SpiLcdDisplay::SetTextFont(vietnamese)) {
        return false;
    }
    fallback_font_ = std::move(text_font);  // the previous one is no longer referenced
    return true;
}

const TriBotDisplay::Pose* TriBotDisplay::FindPose(const char* emotion) {
    for (const auto& item : kEmotions) {
        if (strcmp(item.name, emotion) == 0) {
            return &item.pose;
        }
    }
    return nullptr;
}

void TriBotDisplay::SetRestingEmotion(const char* emotion) {
    if (const Pose* pose = FindPose(emotion)) {
        DisplayLockGuard lock(this);
        resting_ = *pose;
        resting_as_ = strcmp(emotion, "relaxed") == 0 ? "relaxed" : "sleepy";
    }
}

bool TriBotDisplay::SetEmotion(const char* emotion) {
    if (emotion == nullptr || face_ == nullptr) {
        return false;
    }
    DisplayLockGuard lock(this);
    idle_since_ms_ = emotion_ms_ = lv_tick_get();
    emotion_ = emotion;
    if (const Pose* pose = FindPose(emotion)) {
        target_ = *pose;
        return true;
    }
    // Unknown name: keep a sensible face, and tell the caller it was not matched.
    target_ = kEmotions[0].pose;
    return false;
}

void TriBotDisplay::ShowMenu(const std::string& page,
                             const std::vector<std::pair<std::string, std::string>>& rows,
                             int marked) {
    constexpr int kRowHeight = 21;
    constexpr int kNumberWidth = 26;
    DisplayLockGuard lock(this);
    if (face_ == nullptr) {
        return;
    }
    if (menu_ != nullptr) {
        lv_obj_delete(menu_);
        menu_ = nullptr;
    }
    if (rows.empty()) {
        return;
    }
    menu_ = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(menu_);
    lv_obj_set_size(menu_, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_bg_color(menu_, lv_color_hex(0x0B1020), 0);
    lv_obj_set_style_bg_opa(menu_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(menu_, LV_OBJ_FLAG_SCROLLABLE);
    const auto add = [this](const std::string& text, int x, int y, int width, uint32_t color,
                            lv_text_align_t align) {
        lv_obj_t* label = lv_label_create(menu_);
        lv_label_set_long_mode(label,
                               LV_LABEL_LONG_SCROLL_CIRCULAR);  // Moves only when it is too long
        lv_obj_set_size(label, width, 20);
        lv_obj_set_pos(label, x, y);
        lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
        lv_obj_set_style_text_align(label, align, 0);
        lv_label_set_text(label, text.c_str());
        return label;
    };
    menu_page_ = page;
    menu_hint_ = nullptr;
    menu_heading_ = add("", 2, 1, LV_HOR_RES - 4, 0xFFD23C, LV_TEXT_ALIGN_CENTER);
    UpdateMenuHeading();
    int y = kRowHeight + 1;
    if (marked >= 0) {
        lv_obj_t* bar = lv_obj_create(menu_);
        lv_obj_remove_style_all(bar);
        lv_obj_set_size(bar, LV_HOR_RES, kRowHeight);
        lv_obj_set_pos(bar, 0, y + marked * kRowHeight);
        lv_obj_set_style_bg_color(bar, lv_color_hex(0x2A4A9A), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    }
    for (const auto& [number, label] : rows) {
        add(number, 0, y, kNumberWidth - 6, 0x20D8FF, LV_TEXT_ALIGN_RIGHT);
        add(label, kNumberWidth, y, LV_HOR_RES - kNumberWidth - 2, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
        y += kRowHeight;
    }
}

void TriBotDisplay::UpdateMenuHeading() {
    const auto state = Application::GetInstance().GetDeviceState();
    const char* hint = state == kDeviceStateListening ? "Đang nghe bạn"
                       : state == kDeviceStateIdle    ? "Bấm chọn, giữ mở"
                                                      : "Chờ chút";
    if (hint == menu_hint_) {
        return;
    }
    menu_hint_ = hint;
    lv_label_set_text(menu_heading_, (std::string(hint) + "  " + menu_page_).c_str());
    lv_obj_set_style_text_color(
        menu_heading_, lv_color_hex(state == kDeviceStateListening ? 0x3CF0A0 : 0xFFD23C), 0);
}

void TriBotDisplay::Animate() {
    if (menu_ != nullptr) {
        UpdateMenuHeading();
        return;  // The face is covered
    }
    const uint32_t now = lv_tick_get();
    const auto state = Application::GetInstance().GetDeviceState();
    if (engine_ != nullptr || (state == kDeviceStateIdle && LoadMascot())) {
        AnimateMascot(now);
        return;
    }
    Pose goal = target_;

    if (state != kDeviceStateIdle) {
        idle_since_ms_ = now;
    } else if (now - idle_since_ms_ > kSleepyAfterMs) {
        goal = resting_;
    }

    if (state == kDeviceStateSpeaking) {
        goal.mouth_open = 0.15f + 0.75f * fabsf(sinf(now * 0.011f) * sinf(now * 0.0047f + 1.0f));
    } else if (state == kDeviceStateListening) {
        // Attentive: slightly wider eyes that breathe.
        goal.eye_open = fmaxf(goal.eye_open, 1.05f) + 0.06f * sinf(now * 0.005f);
        goal.color = 0x3CF0A0;
    } else if (state == kDeviceStateConnecting || state == kDeviceStateStarting ||
               state == kDeviceStateActivating) {
        goal.gaze_x = 8.0f * sinf(now * 0.004f);
    } else {
        if (now >= next_gaze_ms_) {
            idle_gaze_x_ = RandomBetween(-8, 8);
            idle_gaze_y_ = RandomBetween(-4, 4);
            next_gaze_ms_ = now + RandomBetween(1200, 4000);
        }
        goal.gaze_x += idle_gaze_x_;
        goal.gaze_y += idle_gaze_y_;
    }

    if (now >= next_blink_ms_) {
        blink_start_ms_ = now;
        next_blink_ms_ = now + RandomBetween(2200, 6000);
    }

    Pose next = current_;
    Ease(next.eye_open, goal.eye_open, 0.35f);
    Ease(next.eye_width, goal.eye_width, 0.35f);
    Ease(next.brow, goal.brow, 0.3f);
    Ease(next.smile, goal.smile, 0.3f);
    Ease(next.mouth_open, goal.mouth_open, 0.5f);
    Ease(next.gaze_x, goal.gaze_x, 0.3f);
    Ease(next.gaze_y, goal.gaze_y, 0.3f);
    next.happy_eyes = goal.happy_eyes;
    next.wink = goal.wink;
    next.tears = goal.tears;
    next.hearts = goal.hearts;
    next.color = goal.color;
    current_ = next;
    const Look look = Measure(now);
    if (look != drawn_) {
        drawn_ = look;
        lv_obj_invalidate(face_);
    }
}

bool TriBotDisplay::LoadMascot() {
    if (!pack_.empty()) {
        return false;  // Tried before
    }
    void* data = nullptr;
    size_t size = 0;
    pack_.assign(1, 0);
    if (!Assets::GetInstance().GetAssetData("mascot.bin", data, size)) {
        ESP_LOGW(TAG, "No mascot in the assets");
        return false;
    }
    // A copy, because the assets can be replaced while the robot runs.
    pack_.assign(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
    auto engine = std::make_unique<MascotEngine>(LV_HOR_RES, LV_VER_RES);
    if (!engine->Load(pack_.data(), pack_.size())) {
        ESP_LOGE(TAG, "The mascot file is damaged");
        return false;
    }
    ESP_LOGI(TAG, "Mascot: %u sprites, %u expressions, %u bytes",
             static_cast<unsigned>(engine->pack().sprite_count()),
             static_cast<unsigned>(engine->pack().expression_count()), static_cast<unsigned>(size));
    if (xTaskCreatePinnedToCoreWithCaps(
            [](void* self) { static_cast<TriBotDisplay*>(self)->DrawMascots(); }, "mascot", 4096,
            this, 1, &artist_, tskNO_AFFINITY, MALLOC_CAP_SPIRAM) != pdPASS) {
        return false;
    }
    engine_ = std::move(engine);
    picture_.header.magic = LV_IMAGE_HEADER_MAGIC;
    picture_.header.cf = LV_COLOR_FORMAT_RGB565;
    picture_.header.w = LV_HOR_RES;
    picture_.header.h = LV_VER_RES;
    picture_.header.stride = LV_HOR_RES * 2;
    picture_.data = reinterpret_cast<const uint8_t*>(engine_->pixels());
    picture_.data_size = LV_HOR_RES * LV_VER_RES * 2;
    image_ = lv_image_create(lv_screen_active());
    lv_image_set_src(image_, &picture_);
    lv_obj_set_pos(image_, 0, 0);
    lv_obj_move_to_index(image_, lv_obj_get_index(face_) + 1);
    lv_obj_add_flag(face_, LV_OBJ_FLAG_HIDDEN);
    director_.Announce("wake", lv_tick_get(), 1800);
    return true;
}

void TriBotDisplay::DrawMascots() {
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const int64_t started = esp_timer_get_time();
        changed_ = engine_->Render(input_);
        drawing_us_ = static_cast<uint32_t>(esp_timer_get_time() - started);
        drawing_ = false;
    }
}

void TriBotDisplay::AnimateMascot(uint32_t now) {
    if (drawing_) {
        late_frames_ = std::min<uint32_t>(late_frames_ + 4, 100);
        return;
    }
    if (!changed_.empty()) {
        engine_->Commit(changed_);
        lv_area_t area;
        lv_obj_get_coords(image_, &area);
        area.x1 += changed_.x;
        area.y1 += changed_.y;
        area.x2 = area.x1 + changed_.width - 1;
        area.y2 = area.y1 + changed_.height - 1;
        lv_obj_invalidate_area(image_, &area);
        stats_.drawn++;
        stats_.area += changed_.width * changed_.height;
        changed_ = {};
    }
    stats_.busy_us += drawing_us_;
    stats_.longest_us = std::max(stats_.longest_us, drawing_us_);
    stats_.ticks++;
    const auto state = Application::GetInstance().GetDeviceState();
    MascotDirector::Scene scene;
    switch (state) {
        case kDeviceStateIdle:
            scene.state = MascotDirector::State::kIdle;
            break;
        case kDeviceStateListening:
            scene.state = MascotDirector::State::kListening;
            break;
        case kDeviceStateSpeaking:
            scene.state = MascotDirector::State::kSpeaking;
            break;
        case kDeviceStateConnecting:
            scene.state = MascotDirector::State::kConnecting;
            break;
        default:
            scene.state = MascotDirector::State::kBusy;
            break;
    }
    scene.music = state == kDeviceStateIdle && MusicPlayer::GetInstance().IsPlaying();
    if (state != kDeviceStateIdle || scene.music) {
        idle_since_ms_ = now;
    }
    if (tender_ && static_cast<int32_t>(now - tender_until_ms_) >= 0) {
        tender_ = false;
    }
    scene.tender = tender_;
    scene.humour = humour_;
    scene.emotion = emotion_.c_str();
    scene.emotion_is_fresh = now - emotion_ms_ < kFreshEmotionMs;
    scene.resting = now - idle_since_ms_ > kSleepyAfterMs;
    scene.resting_as = resting_as_;

    MascotEngine::Input input;
    input.now_ms = now;
    if (meter_ != nullptr && (scene.music || state == kDeviceStateSpeaking)) {
        meter_->Analyze(
            static_cast<uint32_t>(esp_timer_get_time() / 1000));  // The clock of the audio codec
        scene.beats_per_minute = meter_->beats_per_minute();
        if (scene.music) {
            input.bars = meter_->bands();
            input.beat = tender_ ? 0 : meter_->beat();
        } else {
            // Opens at once and closes one step per frame, like a mouth.
            const float loud = meter_->loudness();
            mouth_ = std::max(loud > 0.5f ? 2 : loud > 0.18f ? 1 : 0, mouth_ - 1);
            input.mouth = mouth_;
        }
    }
    engine_->Play(director_.Choose(scene, now, esp_random()), now);

    if (now >= next_gaze_ms_) {
        const bool attentive = state == kDeviceStateListening || tender_;
        idle_gaze_x_ = attentive ? 0 : RandomBetween(-3, 3);
        idle_gaze_y_ = attentive ? 0 : RandomBetween(-1, 1);
        next_gaze_ms_ = now + RandomBetween(1200, 4000);
    }
    Ease(current_.gaze_x, idle_gaze_x_, 0.3f);
    Ease(current_.gaze_y, idle_gaze_y_, 0.3f);
    input.gaze_x = std::round(current_.gaze_x * 4) / 4;
    input.gaze_y = std::round(current_.gaze_y * 4) / 4;
    if (now >= next_blink_ms_) {
        blink_start_ms_ = now;
        next_blink_ms_ =
            now + (RandomBetween(0, 5) == 0 ? 350 : RandomBetween(2200, 6000));  // Sometimes twice
    }
    const bool subtitle =
        bottom_bar_ != nullptr && !lv_obj_has_flag(bottom_bar_, LV_OBJ_FLAG_HIDDEN);
    const float covered =
        subtitle ? std::min<int>(lv_obj_get_height(bottom_bar_), LV_VER_RES / 3) : 0;
    Ease(lift_, covered, 0.4f);
    lift_ = std::fabs(lift_ - covered) < 0.5f ? covered : lift_;
    input.lift = lift_;
    input.blink = now - blink_start_ms_ < 130;
    const lv_color_t background = static_cast<LvglTheme*>(current_theme_)->background_color();
    input.background = background.red << 16 | background.green << 8 | background.blue;

    input_ = input;
    drawing_ = true;
    xTaskNotifyGive(artist_);

    // Fewer frames while asleep, or when frames come late because audio and network need the time.
    const uint32_t period = frame_ms_;
    late_frames_ = now - last_frame_ms_ > period * 3 / 2 ? std::min<uint32_t>(late_frames_ + 4, 100)
                   : late_frames_ > 0                    ? late_frames_ - 1
                                                         : 0;
    last_frame_ms_ = now;
    // Standing around moves slowly, so it looks the same with fewer frames.
    const bool lively = state != kDeviceStateIdle || scene.music || scene.emotion_is_fresh;
    const uint32_t wanted = scene.resting                  ? kRestingFrameMs
                            : scene.music                  ? kMusicFrameMs
                            : !lively || late_frames_ > 40 ? kSlowFrameMs
                                                           : kMascotFrameMs;
    if (wanted != period && (wanted > period || late_frames_ == 0)) {
        lv_timer_set_period(timer_, wanted);
        frame_ms_ = wanted;
    }
}

void TriBotDisplay::SetHumour(Humour humour) {
    DisplayLockGuard lock(this);
    humour_ = humour;
}

void TriBotDisplay::BeTender(uint32_t ms) {
    DisplayLockGuard lock(this);
    tender_ = ms > 0;
    tender_until_ms_ = lv_tick_get() + ms;
}

void TriBotDisplay::Announce(const char* cue, uint32_t ms) {
    DisplayLockGuard lock(this);
    idle_since_ms_ = lv_tick_get();
    director_.Announce(cue, lv_tick_get(), ms);
}

std::string TriBotDisplay::DescribeAnimation() {
    DisplayLockGuard lock(this);
    const uint32_t now = lv_tick_get();
    const uint32_t elapsed = std::max<uint32_t>(now - stats_.since_ms, 1);
    char text[256];
    snprintf(text, sizeof(text),
             "{\"clip\":\"%s\",\"ticks_per_s\":%.1f,\"frames_per_s\":%.1f,\"average_us\":%u,"
             "\"longest_us\":%u,"
             "\"changed_percent\":%u,\"period_ms\":%u,\"beats_per_minute\":%d}",
             engine_ != nullptr && engine_->clip() != nullptr ? engine_->clip()->name : "",
             1000.0 * stats_.ticks / elapsed, 1000.0 * stats_.drawn / elapsed,
             static_cast<unsigned>(stats_.busy_us / std::max<uint32_t>(stats_.ticks, 1)),
             static_cast<unsigned>(stats_.longest_us),
             static_cast<unsigned>(stats_.area / std::max<uint32_t>(stats_.drawn, 1) * 100 /
                                   (LV_HOR_RES * LV_VER_RES)),
             static_cast<unsigned>(frame_ms_), meter_ != nullptr ? meter_->beats_per_minute() : 0);
    stats_ = {};
    stats_.since_ms = now;
    return text;
}

TriBotDisplay::Look TriBotDisplay::Measure(uint32_t now) const {
    const Pose& p = current_;
    const uint32_t blink_age = now - blink_start_ms_;
    const bool blinking = blink_start_ms_ != 0 && blink_age < kBlinkMs;
    return {static_cast<int>(38 * p.eye_open),
            static_cast<int>(28 * p.eye_width),
            static_cast<int>(36 * p.brow),
            static_cast<int>(35 * p.smile),
            p.mouth_open > 0.12f ? static_cast<int>(16 * p.mouth_open) + 1 : 0,
            static_cast<int>(p.gaze_x),
            static_cast<int>(p.gaze_y),
            p.happy_eyes,
            p.wink,
            p.tears ? static_cast<int>(now / 40) : -1,
            p.hearts ? static_cast<int>(2.0f * sinf(now * 0.008f)) : -9,
            static_cast<int>(p.color),
            blinking ? static_cast<int>(blink_age) : -1};
}

void TriBotDisplay::Draw(lv_layer_t* layer, const lv_area_t& area) const {
    const Pose& p = current_;
    const lv_color_t color = lv_color_hex(p.color);
    const lv_color_t background = static_cast<LvglTheme*>(current_theme_)->background_color();
    const uint32_t now = lv_tick_get();
    const int cx = (area.x1 + area.x2) / 2 + static_cast<int>(p.gaze_x);
    const int eye_y = area.y1 + 32 + static_cast<int>(p.gaze_y);

    float blink = 1.0f;
    const uint32_t blink_age = now - blink_start_ms_;
    if (blink_start_ms_ != 0 && blink_age < kBlinkMs) {
        blink = fabsf(1.0f - 2.0f * blink_age / kBlinkMs);
    }

    for (int side = -1; side <= 1; side += 2) {
        const int ex = cx + side * 32;
        if (p.hearts) {
            const int pulse = static_cast<int>(2.0f * sinf(now * 0.008f));
            const int r = 8 + pulse / 2;
            FillRect(layer, ex - 2 * r + 2, eye_y - r - 3, 2 * r, 2 * r, LV_RADIUS_CIRCLE, color);
            FillRect(layer, ex - 2, eye_y - r - 3, 2 * r, 2 * r, LV_RADIUS_CIRCLE, color);
            Line(layer, ex - r, eye_y + 1, ex, eye_y + r + 3, r, color);
            Line(layer, ex + r, eye_y + 1, ex, eye_y + r + 3, r, color);
            continue;
        }
        if (p.happy_eyes || (p.wink && side > 0)) {
            Arc(layer, ex, eye_y + 8, 16, 205, 335, 7, color);
            continue;
        }
        const int w = static_cast<int>(28 * p.eye_width);
        int h = static_cast<int>(38 * p.eye_open * blink);
        if (h < 4) {
            h = 4;
        }
        const int top = eye_y - h / 2;
        FillRect(layer, ex - w / 2, top, w, h, h < 18 ? h / 2 : 9, color);
        if (h > 14 && fabsf(p.brow) > 0.1f) {
            // A background-coloured lid cuts the eye at an angle.
            const float tilt = 9.0f * p.brow * -side;
            Line(layer, ex - w / 2 - 3, top - 2 - tilt, ex + w / 2 + 3, top - 2 + tilt, 12,
                 background);
        }
        if (p.tears) {
            const int fall = (now / 40 + (side > 0 ? 12 : 0)) % 26;
            FillRect(layer, ex - 3, eye_y + 16 + fall, 6, 9, 3, lv_color_hex(0x9CD2FF));
        }
    }

    const int mouth_y = area.y1 + 68 + static_cast<int>(p.gaze_y / 2);
    if (p.mouth_open > 0.12f) {
        const int w = static_cast<int>(26 + 8 * fabsf(p.smile) - 6 * p.mouth_open);
        const int h = static_cast<int>(4 + 16 * p.mouth_open);
        FillRect(layer, cx - w / 2, mouth_y - h / 2, w, h, h / 2, color);
        if (h > 11) {
            FillRect(layer, cx - w / 2 + 4, mouth_y - h / 2 + 4, w - 8, h - 8, (h - 8) / 2,
                     background);
        }
    } else if (fabsf(p.smile) < 0.12f) {
        FillRect(layer, cx - 11, mouth_y - 2, 22, 4, 2, color);
    } else {
        // Bigger smiles use a wider sweep of the same arc.
        const int half = static_cast<int>(25 + 35 * fabsf(p.smile));
        if (p.smile > 0) {
            Arc(layer, cx, mouth_y - 13, 18, 90 - half, 90 + half, 5, color);
        } else {
            Arc(layer, cx, mouth_y + 15, 18, 270 - half, 270 + half, 5, color);
        }
    }
}
