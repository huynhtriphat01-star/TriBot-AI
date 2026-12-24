#include "tribot_display.h"

#include <esp_random.h>
#include <cmath>
#include <cstring>

#include "application.h"
#include "lvgl_font.h"
#include "lvgl_theme.h"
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

int RandomBetween(int low, int high) { return low + static_cast<int>(esp_random() % (high - low + 1)); }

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

void Arc(lv_layer_t* layer, int cx, int cy, int radius, int start, int end, int width, lv_color_t color) {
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
    {"embarrassed", {.eye_open = 0.6f, .brow = -0.3f, .smile = 0.2f, .gaze_x = 5, .gaze_y = 4, .color = 0xFF96AA}},
    {"surprised", {.eye_open = 1.2f, .smile = 0.0f, .mouth_open = 0.9f}},
    {"shocked", {.eye_open = 1.25f, .eye_width = 1.1f, .smile = 0.0f, .mouth_open = 1.0f, .color = 0xFFFFFF}},
    {"thinking", {.eye_open = 0.8f, .smile = 0.0f, .gaze_x = 7, .gaze_y = -6, .color = 0xB48CFF}},
    {"confused", {.eye_open = 0.9f, .brow = -0.5f, .smile = -0.2f, .gaze_x = -6, .gaze_y = -3, .color = 0xB48CFF}},
    {"winking", {.smile = 0.8f, .wink = true}},
    {"cool", {.eye_open = 0.45f, .eye_width = 1.25f, .smile = 0.6f, .color = 0x3CF0A0}},
    {"confident", {.eye_open = 0.7f, .brow = 0.4f, .smile = 0.7f, .color = 0x3CF0A0}},
    {"relaxed", {.smile = 0.5f, .happy_eyes = true, .color = 0x3CF0A0}},
    {"delicious", {.smile = 1.0f, .mouth_open = 0.4f, .happy_eyes = true, .color = 0xFFA03C}},
    {"silly", {.eye_open = 1.1f, .smile = 1.0f, .mouth_open = 0.5f, .wink = true, .color = 0xFFD23C}},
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
    lv_timer_create(
        [](lv_timer_t* timer) {
            static_cast<TriBotDisplay*>(lv_timer_get_user_data(timer))->Animate();
        },
        kFrameMs, this);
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
    }
}

bool TriBotDisplay::SetEmotion(const char* emotion) {
    if (emotion == nullptr || face_ == nullptr) {
        return false;
    }
    DisplayLockGuard lock(this);
    idle_since_ms_ = lv_tick_get();
    if (const Pose* pose = FindPose(emotion)) {
        target_ = *pose;
        return true;
    }
    // Unknown name: keep a sensible face, and tell the caller it was not matched.
    target_ = kEmotions[0].pose;
    return false;
}

void TriBotDisplay::Animate() {
    const uint32_t now = lv_tick_get();
    const auto state = Application::GetInstance().GetDeviceState();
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
            Line(layer, ex - w / 2 - 3, top - 2 - tilt, ex + w / 2 + 3, top - 2 + tilt, 12, background);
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
            FillRect(layer, cx - w / 2 + 4, mouth_y - h / 2 + 4, w - 8, h - 8, (h - 8) / 2, background);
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
