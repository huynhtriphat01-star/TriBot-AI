#ifndef MASCOT_MOTION_H
#define MASCOT_MOTION_H

#include <cstdint>
#include <span>

namespace mascot {

// How far the body is from standing still.
struct Pose {
    float x = 0, y = 0;                 // Pixels, y < 0 is up
    float stretch = 1;                  // Height. The width makes up for it, like something soft
    float tilt = 0;                     // Degrees
    float arm_left = 0, arm_right = 0;  // Degrees added to the arms, upward
    float prop = 0;                     // Pixels for things floating beside the body

    static Pose Mix(const Pose& a, const Pose& b, float amount);
};

enum class Motion : uint8_t {
    kStill,
    kBreathe,
    kDeepBreathe,
    kBob,
    kBounce,
    kHop,
    kSway,
    kRock,
    kNod,
    kShake,
    kWiggle,
    kTremble,
    kSquash,
    kStretch,
    kWave,
    kCheer,
    kClap,
    kLeanIn,
    kLeanBack,
    kPeek,
    kDoze,
    kWake,
    kPop,
    kDroop,
    kTwist,
    kHeadbang,
    kStep,
    kJig,
    kCount
};

// The pose of a motion at `phase` 0..1 of its period.
Pose Sample(Motion motion, float phase);

// Who a clip is fit for. Someone who is sad only gets the gentle ones.
enum class Tone : uint8_t { kGentle, kNormal, kPlayful, kSilly };

struct Clip {
    const char* name;
    const char* cue;   // When to use it: an emotion of the assistant, a robot state or an event
    const char* face;  // Expression in the mascot pack
    Motion motion;
    uint16_t period_ms;
    uint16_t hold_ms;  // Then another clip of the same cue may follow
    Tone tone;
};

std::span<const Clip> Clips();
const Clip* FindClip(const char* name);

}  // namespace mascot

#endif  // MASCOT_MOTION_H
