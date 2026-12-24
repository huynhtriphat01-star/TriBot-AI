#ifndef TRIBOT_DISPLAY_H
#define TRIBOT_DISPLAY_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "display/lcd_display.h"
#include "mascot_director.h"
#include "mascot_engine.h"
#include "sound_meter.h"

// 160x128 LCD with an animated mascot that fills the screen, and makes room for a subtitle. It
// comes from `mascot.bin` in the assets; without that file a simple robot face is drawn instead.
class TriBotDisplay : public SpiLcdDisplay {
public:
    using SpiLcdDisplay::SpiLcdDisplay;

    void SetupUI() override;
    bool SetEmotion(const char* emotion) override;
    // The face shown once the robot has been left alone for a while.
    void SetRestingEmotion(const char* emotion);
    // Lets the mascot speak and dance to what the speaker plays.
    void SetSoundMeter(SoundMeter* meter) { meter_ = meter; }
    void SetHumour(Humour humour);
    // Only gentle faces for this long, because the user is having a hard time.
    void BeTender(uint32_t ms);
    // Shows an event such as "greet" or "celebrate". `cue` must be a constant.
    void Announce(const char* cue, uint32_t ms);
    // Covers the face with a numbered list, headed by whether the robot is listening. No rows
    // remove it.
    void ShowMenu(const std::string& page,
                  const std::vector<std::pair<std::string, std::string>>& rows, int marked);
    // Frames per second and drawing time since the last call, as JSON.
    std::string DescribeAnimation();
    // Keeps the Vietnamese font first; `text_font` only supplies other scripts.
    bool SetTextFont(std::shared_ptr<LvglFont> text_font) override;

private:
    // Everything the face is drawn from. Values ease toward the current target.
    struct Pose {
        float eye_open = 1.0f;  // 0 closed .. 1.2 wide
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
    lv_obj_t* menu_ = nullptr;
    lv_obj_t* menu_heading_ = nullptr;
    std::string menu_page_;
    const char* menu_hint_ = nullptr;
    void UpdateMenuHeading();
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

    // What is on the screen, in pixels. Drawing takes a third of a core, so equal frames are
    // skipped.
    using Look = std::array<int, 13>;
    Look drawn_{};

    std::vector<uint8_t> pack_;
    std::unique_ptr<MascotEngine> engine_;  // Null while the robot face is used
    MascotDirector director_;
    SoundMeter* meter_ = nullptr;
    lv_image_dsc_t picture_ = {};
    lv_obj_t* image_ = nullptr;
    float lift_ = 0;  // Height of the subtitle, eased
    lv_timer_t* timer_ = nullptr;
    Humour humour_ = Humour::kLight;
    uint32_t tender_until_ms_ = 0;
    bool tender_ = false;
    uint32_t emotion_ms_ = 0;
    std::string emotion_ = "neutral";
    const char* resting_as_ = "sleepy";
    int mouth_ = 0;
    uint32_t frame_ms_ = 0;  // Period of timer_
    uint32_t late_frames_ = 0, last_frame_ms_ = 0;
    struct {
        uint32_t since_ms = 0, ticks = 0, drawn = 0, busy_us = 0, longest_us = 0, area = 0;
    } stats_;

    // The mascot is drawn by a task of its own, on whichever core is free. The two take turns:
    // the display hands over an input, and collects the finished picture on its next tick.
    TaskHandle_t artist_ = nullptr;
    std::atomic<bool> drawing_{false};
    MascotEngine::Input input_;
    MascotEngine::Rect changed_;
    uint32_t drawing_us_ = 0;

    bool LoadMascot();
    void DrawMascots();
    void AnimateMascot(uint32_t now);
    Look Measure(uint32_t now) const;
    void Animate();
    void Draw(lv_layer_t* layer, const lv_area_t& area) const;
};

#endif  // TRIBOT_DISPLAY_H
