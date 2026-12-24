#ifndef MASCOT_DIRECTOR_H
#define MASCOT_DIRECTOR_H

#include <cstdint>
#include <string>

#include "mascot_motion.h"

// How much joking the owner allows on the robot's face.
enum class Humour : uint8_t { kOff, kLight, kFull };

// Decides which clip fits the moment. While the user is having a hard time it only picks clips
// marked gentle, whatever the assistant or the humour setting asks for.
class MascotDirector {
public:
    enum class State : uint8_t { kIdle, kListening, kSpeaking, kConnecting, kBusy };

    struct Scene {
        State state = State::kIdle;
        const char* emotion = "neutral";  // From the assistant, or the name of a status icon
        bool emotion_is_fresh = false;
        bool resting = false;             // Left alone for a while
        const char* resting_as = "sleepy";
        bool music = false;
        int beats_per_minute = 0;
        bool tender = false;              // The user spoke of something hard
        Humour humour = Humour::kLight;
    };

    // Something that just happened, shown before anything else for `ms`.
    void Announce(const char* cue, uint32_t now_ms, uint32_t ms);
    const mascot::Clip* Choose(const Scene& scene, uint32_t now_ms, uint32_t random);

    static const char* CueFor(const Scene& scene);
    static mascot::Tone Limit(const Scene& scene);

private:
    const char* event_ = nullptr;
    uint32_t event_until_ = 0;
    const char* cue_ = "";
    mascot::Tone limit_ = mascot::Tone::kGentle;
    const mascot::Clip* clip_ = nullptr;
    uint32_t until_ = 0;
};

#endif  // MASCOT_DIRECTOR_H
