#ifndef MASCOT_ENGINE_H
#define MASCOT_ENGINE_H

#include <cstdint>
#include <memory>
#include <vector>

#include "mascot_motion.h"
#include "mascot_pack.h"

// Draws a mascot pack into RGB565 pixels: moves its layers, blinks, speaks, and reports the part of
// the picture that changed. Knows nothing about the display, so it also runs on a PC.
class MascotEngine {
public:
    static constexpr int kBars = 16;

    struct Input {
        uint32_t now_ms = 0;
        bool blink = false;
        int mouth = 0;            // 0 as drawn, 1 half open, 2 open
        float gaze_x = 0, gaze_y = 0;
        float beat = 0;           // 0..1, a push on the beat of the music
        const float* bars = nullptr;  // kBars heights 0..1 behind the mascot, or none
        float lift = 0;           // Pixels covered at the bottom; the mascot stands higher and gets smaller
        uint32_t background = 0;  // 0xRRGGBB
    };
    struct Rect {
        int x = 0, y = 0, width = 0, height = 0;
        bool empty() const { return width == 0; }
    };

    MascotEngine(int width, int height);
    bool Load(const uint8_t* data, size_t size);
    bool loaded() const { return pack_.loaded(); }
    const MascotPack& pack() const { return pack_; }

    void Play(const mascot::Clip* clip, uint32_t now_ms);
    const mascot::Clip* clip() const { return clip_; }

    // Draws the next picture and returns the part that differs from pixels(), empty when none does.
    // It may run on another task, as long as nothing else is called meanwhile.
    Rect Render(const Input& input);
    // Moves the changed part into pixels().
    void Commit(const Rect& changed);
    const uint16_t* pixels() const { return front_.data(); }

private:
    struct Draw {
        uint16_t sprite;
        int x, y;                // 1/8 pixel
        int xx, xy, yx, yy;      // 1/1024: where the sprite's axes point
        bool operator==(const Draw&) const = default;
    };
    struct Cached {
        uint16_t sprite;
        uint32_t used;
        size_t bytes;
        std::unique_ptr<uint32_t, void (*)(void*)> pixels;
    };

    const int width_, height_;
    MascotPack pack_;
    const mascot::Clip* clip_ = nullptr;
    const MascotPack::Expression* face_ = nullptr;
    uint32_t started_ms_ = 0;
    mascot::Pose from_, pose_;
    std::vector<uint16_t> front_, back_;
    std::vector<Draw> draws_, last_draws_;
    std::vector<int> bars_, last_bars_;
    int floor_ = 0, last_floor_ = 0;  // Where the bars stand
    uint32_t last_background_ = 0xFF000000;
    std::vector<Cached> cache_;
    size_t cached_bytes_ = 0;
    uint32_t clock_ = 0;

    void Arrange(const Input& input);
    void Blit(const Draw& draw);
    const uint32_t* Pixels(uint16_t sprite);  // Null when the memory is full
};

#endif  // MASCOT_ENGINE_H
