#include "mascot_director.h"

#include <algorithm>
#include <cstring>

using mascot::Clip;
using mascot::Tone;

namespace {
bool Same(const char* a, const char* b) { return strcmp(a, b) == 0; }

bool HasClips(const char* cue, Tone limit) {
    const auto clips = mascot::Clips();
    return std::any_of(clips.begin(), clips.end(),
                       [&](const Clip& c) { return Same(c.cue, cue) && c.tone <= limit; });
}
}  // namespace

const char* MascotDirector::CueFor(const Scene& scene) {
    // Status icons of the firmware
    static constexpr struct {
        const char* icon;
        const char* cue;
    } kIcons[] = {{"triangle_exclamation", "trouble"},
                  {"cloud_slash", "trouble"},
                  {"gear", "busy"},
                  {"link", "busy"},
                  {"download", "busy"},
                  {"robot_2", "neutral"}};
    const char* emotion = scene.emotion;
    for (const auto& icon : kIcons) {
        if (Same(emotion, icon.icon)) {
            emotion = icon.cue;
        }
    }
    switch (scene.state) {
        case State::kListening:
            return scene.tender ? "tender" : "listen";
        case State::kConnecting:
            return "think";
        case State::kBusy:
            return Same(emotion, "trouble") ? "trouble" : "busy";
        case State::kSpeaking:
            return emotion;
        case State::kIdle:
            break;
    }
    if (scene.music) {
        return scene.tender || scene.beats_per_minute < 70 ? "music_calm"
               : scene.beats_per_minute > 125              ? "music_fast"
                                                           : "music";
    }
    if (scene.emotion_is_fresh || Same(emotion, "trouble")) {
        return emotion;
    }
    return scene.resting ? scene.resting_as : scene.tender ? "tender" : "idle";
}

Tone MascotDirector::Limit(const Scene& scene) {
    if (scene.tender) {
        return Tone::kGentle;
    }
    return scene.humour == Humour::kFull    ? Tone::kSilly
           : scene.humour == Humour::kLight ? Tone::kPlayful
                                            : Tone::kNormal;
}

void MascotDirector::Announce(const char* cue, uint32_t now_ms, uint32_t ms) {
    event_ = cue;
    event_until_ = now_ms + ms;
    until_ = now_ms;
}

const Clip* MascotDirector::Choose(const Scene& scene, uint32_t now_ms, uint32_t random) {
    if (event_ != nullptr && static_cast<int32_t>(now_ms - event_until_) >= 0) {
        event_ = nullptr;
    }
    const Tone limit = Limit(scene);
    const char* cue = event_ != nullptr ? event_ : CueFor(scene);
    if (!HasClips(cue, limit)) {
        // Nothing fitting: an unknown emotion, or a joke at the wrong moment.
        cue = scene.tender ? "tender" : "neutral";
    }
    // The tempo is only an estimate that wanders, so a dance is finished before another kind
    // starts.
    const bool dancing = strncmp(cue, "music", 5) == 0 && strncmp(cue_, "music", 5) == 0;
    if (clip_ != nullptr && (dancing || Same(cue, cue_)) && limit == limit_ &&
        static_cast<int32_t>(now_ms - until_) < 0) {
        return clip_;
    }
    const Clip* fitting[24];
    size_t count = 0;
    for (const auto& clip : mascot::Clips()) {
        if (count < std::size(fitting) && Same(clip.cue, cue) && clip.tone <= limit) {
            fitting[count++] = &clip;
        }
    }
    if (count == 0) {
        return clip_;
    }
    size_t pick = random % count;
    if (fitting[pick] == clip_) {
        pick = (pick + 1) % count;
    }
    clip_ = fitting[pick];
    cue_ = clip_->cue;
    limit_ = limit;
    until_ = now_ms + clip_->hold_ms;
    return clip_;
}
