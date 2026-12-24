#ifndef TRIBOT_DISPLAY_H
#define TRIBOT_DISPLAY_H

#include <array>

#include "display/lcd_display.h"

// 160x128 LCD with an animated robot face between the status bar and the subtitle.
class TriBotDisplay : public SpiLcdDisplay {
public:
    using SpiLcdDisplay::SpiLcdDisplay;

    void SetupUI() override;
    bool SetEmotion(const char* emotion) override;
    // The face shown once the robot has been left alone for a while.
    void SetRestingEmotion(const char* emotion);
    // Keeps the Vietnamese font first; `text_font` only supplies other scripts.
    bool SetTextFont(std::shared_ptr<LvglFont> text_font) override;

private:
    // Everything the face is drawn from. Values ease toward the current target.
    struct Pose {
        float eye_open = 1.0f;    // 0 closed .. 1.2 wide
        float eye_width = 1.0f;
        float brow = 0.0f;        // -1 sad tilt .. +1 angry tilt
        float smile = 0.35f;      // -1 frown .. +1 grin
        float mouth_open = 0.0f;  // 0 line .. 1 open
        float gaze_x = 0.0f;      // pixels
        float gaze_y = 0.0f;
        bool happy_eyes = false;  // arcs instead of blocks
        bool wink = false;
        bool tears = false;
        bool hearts = false;
        uint32_t color = 0x20D8FF;
    };

    struct Emotion {
        const char* name;
        Pose pose;
    };

    static const Emotion kEmotions[];
    static const Pose* FindPose(const char* emotion);

    lv_obj_t* face_ = nullptr;
    std::shared_ptr<LvglFont> fallback_font_;
    Pose target_;
    Pose resting_;
    Pose current_;
    uint32_t next_blink_ms_ = 2000;
    uint32_t blink_start_ms_ = 0;
    uint32_t next_gaze_ms_ = 1500;
    uint32_t idle_since_ms_ = 0;
    float idle_gaze_x_ = 0.0f;
    float idle_gaze_y_ = 0.0f;

    // What is on the screen, in pixels. Drawing takes a third of a core, so equal frames are skipped.
    using Look = std::array<int, 13>;
    Look drawn_{};

    Look Measure(uint32_t now) const;
    void Animate();
    void Draw(lv_layer_t* layer, const lv_area_t& area) const;
};

#endif  // TRIBOT_DISPLAY_H
