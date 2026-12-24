#include "mascot_motion.h"

#include <cmath>
#include <cstring>
#include <iterator>

namespace mascot {
namespace {
struct Key {
    float t;
    Pose pose;
};

struct Track {
    const Key* keys;
    int count;
};

// Keyframes loop: the last one leads back to the first.
constexpr Key kKeysStill[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
};
constexpr Key kKeysBreathe[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
    {0.5f, {0, 0, 1.025f, 0, 3, 3, -1.5f}},
};
constexpr Key kKeysDeepBreathe[] = {
    {0.0f, {0, 0, 0.95f, 0, 0, 0, 0}},
    {0.5f, {0, 0, 1.09f, 0, 22, 22, -3}},
};
constexpr Key kKeysBob[] = {
    {0.0f, {0, 0, 0.97f, 0, 0, 0, 0}},
    {0.5f, {0, -3, 1.03f, 0, 8, 8, -3}},
};
constexpr Key kKeysBounce[] = {
    {0.0f, {0, 0, 0.88f, 0, -5, -5, 0}},
    {0.2f, {0, -3, 1.07f, 0, 12, 12, -2}},
    {0.5f, {0, -9, 1.02f, 0, 18, 18, -5}},
    {0.8f, {0, -3, 1.07f, 0, 12, 12, -2}},
};
constexpr Key kKeysHop[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
    {0.12f, {0, 0, 0.82f, 0, -10, -10, 1}},
    {0.35f, {0, -14, 1.1f, 0, 35, 35, -7}},
    {0.58f, {0, 0, 0.84f, 0, 0, 0, 1}},
    {0.72f, {0, 0, 1.05f, 0, 0, 0, 0}},
    {0.85f, {0, 0, 1, 0, 0, 0, 0}},
};
constexpr Key kKeysSway[] = {
    {0.0f, {0, 0, 1, -5, 8, -4, -1}},
    {0.5f, {0, 0, 1, 5, -4, 8, 1}},
};
constexpr Key kKeysRock[] = {
    {0.0f, {-4, 0, 0.97f, -9, 20, 0, 0}},
    {0.25f, {0, -3, 1.03f, 0, 10, 10, -3}},
    {0.5f, {4, 0, 0.97f, 9, 0, 20, 0}},
    {0.75f, {0, -3, 1.03f, 0, 10, 10, -3}},
};
constexpr Key kKeysNod[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
    {0.2f, {0, 1, 0.92f, 2, 0, 0, 1}},
    {0.4f, {0, 0, 1.02f, 0, 0, 0, 0}},
    {0.6f, {0, 1, 0.93f, 2, 0, 0, 1}},
    {0.8f, {0, 0, 1, 0, 0, 0, 0}},
};
constexpr Key kKeysShake[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
    {0.15f, {-4, 0, 1, -4, 0, 0, 0}},
    {0.35f, {4, 0, 1, 4, 0, 0, 0}},
    {0.55f, {-3, 0, 1, -3, 0, 0, 0}},
    {0.75f, {2, 0, 1, 2, 0, 0, 0}},
    {0.9f, {0, 0, 1, 0, 0, 0, 0}},
};
constexpr Key kKeysWiggle[] = {
    {0.0f, {-2, 0, 1, -6, 15, -10, 0}},
    {0.25f, {2, 0, 0.97f, 6, -10, 15, -2}},
    {0.5f, {-2, 0, 1, -6, 15, -10, 0}},
    {0.75f, {2, 0, 0.97f, 6, -10, 15, -2}},
};
constexpr Key kKeysTremble[] = {
    {0.0f, {-1, 0, 0.96f, 0, 6, 6, 0}},
    {0.25f, {1, 0, 0.96f, 0, 4, 4, 0}},
    {0.5f, {-1, 0, 0.95f, 0, 6, 6, 0}},
    {0.75f, {1, 0, 0.96f, 0, 4, 4, 0}},
};
constexpr Key kKeysSquash[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
    {0.3f, {0, 0, 0.78f, 0, 25, 25, 3}},
    {0.5f, {0, 0, 1.1f, 0, -5, -5, -3}},
    {0.65f, {0, 0, 0.95f, 0, 0, 0, 0}},
    {0.8f, {0, 0, 1, 0, 0, 0, 0}},
};
constexpr Key kKeysStretch[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
    {0.35f, {0, 0, 1.14f, -3, 60, 60, -4}},
    {0.6f, {0, 0, 1.14f, 3, 65, 65, -4}},
    {0.8f, {0, 0, 0.95f, 0, 0, 0, 0}},
};
constexpr Key kKeysWave[] = {
    {0.0f, {0, 0, 1, -2, 0, -20, 0}},
    {0.25f, {0, -1, 1.02f, 2, 0, 25, -1}},
    {0.5f, {0, 0, 1, -2, 0, -20, 0}},
    {0.75f, {0, -1, 1.02f, 2, 0, 25, -1}},
};
constexpr Key kKeysCheer[] = {
    {0.0f, {0, 0, 0.9f, 0, -30, -30, 0}},
    {0.3f, {0, -10, 1.08f, -4, 15, 15, -6}},
    {0.55f, {0, 0, 0.9f, 0, -25, -25, 0}},
    {0.8f, {0, -10, 1.08f, 4, 15, 15, -6}},
};
constexpr Key kKeysClap[] = {
    {0.0f, {0, 0, 0.98f, 0, 0, 0, 0}},
    {0.25f, {0, -1, 1.02f, 0, 28, 28, -1}},
    {0.5f, {0, 0, 0.98f, 0, 0, 0, 0}},
    {0.75f, {0, -1, 1.02f, 0, 28, 28, -1}},
};
constexpr Key kKeysLeanIn[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
    {0.3f, {0, 1, 1.05f, -7, 5, 10, 0}},
    {0.7f, {0, 1, 1.06f, -7, 5, 14, -1}},
};
constexpr Key kKeysLeanBack[] = {
    {0.0f, {0, 0, 1, 0, 0, 0, 0}},
    {0.3f, {3, 0, 0.97f, 8, 10, 0, 0}},
    {0.7f, {3, 0, 0.98f, 8, 12, 0, -1}},
};
constexpr Key kKeysPeek[] = {
    {0.0f, {-6, 2, 0.94f, -10, 0, 0, 0}},
    {0.4f, {-6, 2, 0.94f, -10, 0, 0, 0}},
    {0.5f, {6, 2, 0.94f, 10, 0, 0, 0}},
    {0.9f, {6, 2, 0.94f, 10, 0, 0, 0}},
};
constexpr Key kKeysDoze[] = {
    {0.0f, {0, 0, 0.97f, 0, 0, 0, 0}},
    {0.45f, {0, 1, 0.91f, 7, 0, 0, -5}},
    {0.6f, {0, 1, 0.9f, 8, 0, 0, -7}},
    {0.7f, {0, 0, 1, 0, 0, 0, 0}},
};
constexpr Key kKeysWake[] = {
    {0.0f, {0, 0, 0.86f, 6, 0, 0, 0}},
    {0.3f, {0, 0, 0.9f, -3, 10, 10, 0}},
    {0.6f, {0, 0, 1.14f, 0, 120, 120, -3}},
    {0.85f, {0, 0, 0.97f, 0, 10, 10, 0}},
};
constexpr Key kKeysPop[] = {
    {0.0f, {0, 0, 0.8f, 0, 0, 0, 2}},
    {0.15f, {0, -6, 1.16f, 0, 30, 30, -6}},
    {0.35f, {0, 0, 0.94f, 0, 8, 8, 0}},
    {0.5f, {0, 0, 1.02f, 0, 8, 8, -1}},
    {0.7f, {0, 0, 1, 0, 8, 8, 0}},
};
constexpr Key kKeysDroop[] = {
    {0.0f, {0, 0, 0.94f, -3, -4, -4, 0}},
    {0.5f, {0, 1, 0.9f, -4, -6, -6, 2}},
};
constexpr Key kKeysTwist[] = {
    {0.0f, {0, 0, 1, -12, 40, 0, 0}},
    {0.25f, {0, -4, 1.05f, 0, 20, 20, -3}},
    {0.5f, {0, 0, 1, 12, 0, 40, 0}},
    {0.75f, {0, -4, 1.05f, 0, 20, 20, -3}},
};
constexpr Key kKeysHeadbang[] = {
    {0.0f, {0, 0, 1.05f, -6, 10, 10, -2}},
    {0.4f, {0, 2, 0.84f, 8, 30, 30, 2}},
    {0.6f, {0, 0, 1.05f, -6, 10, 10, -2}},
};
constexpr Key kKeysStep[] = {
    {0.0f, {-9, 0, 0.95f, -4, 20, 0, 0}},
    {0.25f, {-4, -5, 1.05f, 0, 10, 10, -3}},
    {0.5f, {9, 0, 0.95f, 4, 0, 20, 0}},
    {0.75f, {4, -5, 1.05f, 0, 10, 10, -3}},
};
constexpr Key kKeysJig[] = {
    {0.0f, {-6, 0, 0.92f, -8, 50, 0, 0}},
    {0.17f, {-2, -8, 1.08f, 0, 20, 20, -4}},
    {0.33f, {4, 0, 0.92f, 8, 0, 50, 0}},
    {0.5f, {6, -8, 1.08f, 4, 0, 60, -4}},
    {0.67f, {2, 0, 0.92f, -6, 40, 0, 0}},
    {0.83f, {-4, -8, 1.08f, 0, 20, 20, -4}},
};

constexpr Track kTracks[] = {
    {kKeysStill, 1},
    {kKeysBreathe, 2},
    {kKeysDeepBreathe, 2},
    {kKeysBob, 2},
    {kKeysBounce, 4},
    {kKeysHop, 6},
    {kKeysSway, 2},
    {kKeysRock, 4},
    {kKeysNod, 5},
    {kKeysShake, 6},
    {kKeysWiggle, 4},
    {kKeysTremble, 4},
    {kKeysSquash, 5},
    {kKeysStretch, 4},
    {kKeysWave, 4},
    {kKeysCheer, 4},
    {kKeysClap, 4},
    {kKeysLeanIn, 3},
    {kKeysLeanBack, 3},
    {kKeysPeek, 4},
    {kKeysDoze, 4},
    {kKeysWake, 4},
    {kKeysPop, 5},
    {kKeysDroop, 2},
    {kKeysTwist, 4},
    {kKeysHeadbang, 3},
    {kKeysStep, 4},
    {kKeysJig, 6},
};
static_assert(std::size(kTracks) == static_cast<size_t>(Motion::kCount));

constexpr Clip kClips[] = {
    {"idle_breathe", "idle", "neutral", Motion::kBreathe, 3600, 9000, Tone::kGentle},
    {"idle_look", "idle", "neutral", Motion::kStill, 4000, 6000, Tone::kGentle},
    {"idle_sway", "idle", "relaxed", Motion::kSway, 4200, 8000, Tone::kGentle},
    {"idle_bob", "idle", "happy", Motion::kBob, 1900, 5000, Tone::kNormal},
    {"idle_stretch", "idle", "relaxed", Motion::kStretch, 3200, 3200, Tone::kNormal},
    {"idle_hum", "idle", "vibe", Motion::kSway, 2600, 7000, Tone::kNormal},
    {"idle_peek", "idle", "peek", Motion::kPeek, 4200, 4200, Tone::kPlayful},
    {"idle_wiggle", "idle", "happy", Motion::kWiggle, 900, 1800, Tone::kPlayful},
    {"idle_hop", "idle", "happy", Motion::kHop, 1400, 1400, Tone::kPlayful},
    {"idle_daydream", "idle", "think", Motion::kLeanBack, 5000, 5000, Tone::kNormal},
    {"idle_silly", "idle", "silly", Motion::kTwist, 1300, 2600, Tone::kSilly},
    {"idle_blanket", "idle", "blanket", Motion::kBreathe, 3600, 7200, Tone::kPlayful},
    {"idle_hush", "idle", "hush", Motion::kLeanIn, 3000, 3000, Tone::kPlayful},
    {"funny_rage", "funny", "rage", Motion::kTremble, 240, 1920, Tone::kSilly},
    {"confused_bonk", "confused", "dizzy", Motion::kSquash, 1600, 3200, Tone::kPlayful},
    {"idle_wink", "idle", "wink", Motion::kPop, 1600, 1600, Tone::kPlayful},
    {"rest_doze", "sleepy", "sleepy", Motion::kDoze, 4200, 12600, Tone::kGentle},
    {"rest_sleep", "sleepy", "sleep", Motion::kBreathe, 4600, 18400, Tone::kGentle},
    {"rest_deep", "sleepy", "sleep", Motion::kDroop, 5200, 15600, Tone::kGentle},
    {"rest_calm", "relaxed", "relaxed", Motion::kBreathe, 4200, 12600, Tone::kGentle},
    {"rest_sway", "relaxed", "relaxed", Motion::kSway, 4800, 9600, Tone::kGentle},
    {"rest_vibe", "relaxed", "vibe", Motion::kBreathe, 3800, 7600, Tone::kGentle},
    {"wake_up", "wake", "happy", Motion::kWake, 1500, 1500, Tone::kGentle},
    {"wake_blink", "wake", "neutral", Motion::kWake, 1800, 1800, Tone::kGentle},
    {"wake_pop", "wake", "surprised", Motion::kPop, 1200, 1200, Tone::kPlayful},
    {"listen_lean", "listen", "listen", Motion::kLeanIn, 3400, 6800, Tone::kGentle},
    {"listen_nod", "listen", "listen", Motion::kNod, 2800, 5600, Tone::kGentle},
    {"listen_still", "listen", "listen", Motion::kBreathe, 3000, 6000, Tone::kGentle},
    {"listen_curious", "listen", "listen", Motion::kSway, 3600, 7200, Tone::kNormal},
    {"think_lean", "think", "think", Motion::kLeanBack, 3000, 6000, Tone::kGentle},
    {"think_sway", "think", "think", Motion::kSway, 2800, 5600, Tone::kGentle},
    {"think_bob", "think", "think", Motion::kBob, 1600, 4800, Tone::kNormal},
    {"think_idea", "idea", "idea", Motion::kPop, 1300, 2600, Tone::kNormal},
    {"tender_listen", "tender", "care", Motion::kBreathe, 4200, 12600, Tone::kGentle},
    {"tender_nod", "tender", "care", Motion::kNod, 3600, 7200, Tone::kGentle},
    {"tender_lean", "tender", "care", Motion::kLeanIn, 4600, 9200, Tone::kGentle},
    {"tender_sway", "tender", "care", Motion::kSway, 5000, 10000, Tone::kGentle},
    {"tender_soft", "tender", "relaxed", Motion::kBreathe, 4600, 9200, Tone::kGentle},
    {"encourage_thumb", "encourage", "encourage", Motion::kNod, 2600, 5200, Tone::kGentle},
    {"encourage_warm", "encourage", "encourage", Motion::kBreathe, 3400, 6800, Tone::kGentle},
    {"encourage_lean", "encourage", "encourage", Motion::kLeanIn, 3400, 6800, Tone::kGentle},
    {"neutral_breathe", "neutral", "neutral", Motion::kBreathe, 3000, 6000, Tone::kGentle},
    {"neutral_nod", "neutral", "neutral", Motion::kNod, 3000, 3000, Tone::kGentle},
    {"neutral_sway", "neutral", "neutral", Motion::kSway, 3200, 6400, Tone::kGentle},
    {"happy_bob", "happy", "happy", Motion::kBob, 1300, 5200, Tone::kNormal},
    {"happy_bounce", "happy", "happy", Motion::kBounce, 900, 2700, Tone::kPlayful},
    {"happy_sway", "happy", "happy", Motion::kSway, 2200, 6600, Tone::kGentle},
    {"happy_clap", "happy", "happy", Motion::kClap, 700, 2100, Tone::kPlayful},
    {"laugh_shake", "laughing", "laugh", Motion::kBounce, 480, 2400, Tone::kPlayful},
    {"laugh_rock", "laughing", "laugh", Motion::kRock, 900, 2700, Tone::kPlayful},
    {"laugh_soft", "laughing", "happy", Motion::kBob, 1000, 4000, Tone::kNormal},
    {"funny_wiggle", "funny", "laugh", Motion::kWiggle, 700, 2800, Tone::kPlayful},
    {"funny_silly", "funny", "silly", Motion::kJig, 1500, 3000, Tone::kSilly},
    {"funny_wink", "funny", "wink", Motion::kRock, 1200, 2400, Tone::kPlayful},
    {"sad_droop", "sad", "sad", Motion::kDroop, 3600, 7200, Tone::kGentle},
    {"sad_sway", "sad", "sad", Motion::kSway, 4600, 9200, Tone::kGentle},
    {"sad_breathe", "sad", "worry", Motion::kBreathe, 3800, 7600, Tone::kGentle},
    {"cry_tremble", "crying", "cry", Motion::kDroop, 2600, 5200, Tone::kGentle},
    {"cry_breathe", "crying", "cry", Motion::kBreathe, 3000, 6000, Tone::kGentle},
    {"angry_tremble", "angry", "angry", Motion::kTremble, 200, 1600, Tone::kNormal},
    {"angry_squash", "angry", "angry", Motion::kSquash, 1400, 2800, Tone::kNormal},
    {"love_bob", "loving", "love", Motion::kBob, 1400, 4200, Tone::kNormal},
    {"love_pop", "loving", "love", Motion::kPop, 1500, 3000, Tone::kPlayful},
    {"love_sway", "loving", "love", Motion::kSway, 2400, 4800, Tone::kGentle},
    {"shy_wiggle", "embarrassed", "shy", Motion::kWiggle, 1500, 3000, Tone::kNormal},
    {"shy_droop", "embarrassed", "shy", Motion::kDroop, 2600, 5200, Tone::kGentle},
    {"surprised_pop", "surprised", "surprised", Motion::kPop, 1300, 2600, Tone::kNormal},
    {"surprised_hop", "surprised", "surprised", Motion::kHop, 1300, 1300, Tone::kPlayful},
    {"shocked_pop", "shocked", "shocked", Motion::kPop, 1200, 2400, Tone::kNormal},
    {"shocked_tremble", "shocked", "shocked", Motion::kTremble, 260, 1560, Tone::kPlayful},
    {"thinking_lean", "thinking", "think", Motion::kLeanBack, 3000, 6000, Tone::kGentle},
    {"thinking_nod", "thinking", "think", Motion::kNod, 3200, 3200, Tone::kGentle},
    {"thinking_idea", "thinking", "idea", Motion::kPop, 1500, 1500, Tone::kPlayful},
    {"wink_pop", "winking", "wink", Motion::kPop, 1500, 3000, Tone::kNormal},
    {"wink_tilt", "winking", "wink", Motion::kSway, 1800, 3600, Tone::kNormal},
    {"cool_lean", "cool", "cool", Motion::kLeanBack, 3000, 6000, Tone::kNormal},
    {"cool_nod", "cool", "cool", Motion::kNod, 1700, 3400, Tone::kNormal},
    {"cool_step", "cool", "cool", Motion::kStep, 1600, 3200, Tone::kPlayful},
    {"yummy_bob", "delicious", "yummy", Motion::kBob, 1100, 3300, Tone::kNormal},
    {"yummy_wiggle", "delicious", "yummy", Motion::kWiggle, 900, 2700, Tone::kPlayful},
    {"kiss_lean", "kissy", "kiss", Motion::kLeanIn, 2200, 4400, Tone::kPlayful},
    {"kiss_pop", "kissy", "kiss", Motion::kPop, 1400, 2800, Tone::kPlayful},
    {"proud_stretch", "confident", "proud", Motion::kStretch, 3000, 3000, Tone::kNormal},
    {"proud_nod", "confident", "proud", Motion::kNod, 2200, 4400, Tone::kGentle},
    {"silly_jig", "silly", "silly", Motion::kJig, 1300, 3900, Tone::kSilly},
    {"silly_twist", "silly", "silly", Motion::kTwist, 1000, 3000, Tone::kSilly},
    {"silly_soft", "silly", "wink", Motion::kWiggle, 1200, 2400, Tone::kPlayful},
    {"confused_tilt", "confused", "confused", Motion::kLeanBack, 2600, 5200, Tone::kGentle},
    {"confused_shake", "confused", "confused", Motion::kShake, 1800, 3600, Tone::kNormal},
    {"confused_look", "confused", "confused", Motion::kPeek, 3400, 3400, Tone::kNormal},
    {"calm_sway", "music_calm", "vibe", Motion::kSway, 3600, 14400, Tone::kGentle},
    {"calm_breathe", "music_calm", "vibe", Motion::kBreathe, 3200, 12800, Tone::kGentle},
    {"calm_hum", "music_calm", "relaxed", Motion::kRock, 3200, 9600, Tone::kGentle},
    {"calm_nod", "music_calm", "vibe", Motion::kNod, 2600, 7800, Tone::kGentle},
    {"dance_groove", "music", "groove", Motion::kRock, 1100, 6600, Tone::kNormal},
    {"dance_bob", "music", "groove", Motion::kBob, 800, 6400, Tone::kNormal},
    {"dance_sing", "music", "sing", Motion::kSway, 1500, 6000, Tone::kNormal},
    {"dance_step", "music", "groove", Motion::kStep, 1200, 7200, Tone::kNormal},
    {"dance_twist", "music", "groove", Motion::kTwist, 1000, 6000, Tone::kPlayful},
    {"dance_clap", "music", "happy", Motion::kClap, 620, 4960, Tone::kPlayful},
    {"dance_jig", "music_fast", "groove", Motion::kJig, 1500, 6000, Tone::kPlayful},
    {"dance_headbang", "music_fast", "cool", Motion::kHeadbang, 620, 4960, Tone::kPlayful},
    {"dance_bounce", "music_fast", "sing", Motion::kBounce, 560, 4480, Tone::kNormal},
    {"dance_wave", "music_fast", "groove", Motion::kCheer, 1100, 5500, Tone::kNormal},
    {"dance_wild", "music_fast", "silly", Motion::kJig, 1000, 4000, Tone::kSilly},
    {"greet_wave", "greet", "greet", Motion::kWave, 800, 3200, Tone::kGentle},
    {"greet_hop", "greet", "greet", Motion::kHop, 1300, 2600, Tone::kPlayful},
    {"greet_bow", "greet", "happy", Motion::kNod, 1800, 1800, Tone::kGentle},
    {"bye_wave", "goodbye", "greet", Motion::kWave, 1000, 4000, Tone::kGentle},
    {"bye_soft", "goodbye", "relaxed", Motion::kWave, 1300, 3900, Tone::kGentle},
    {"bye_kiss", "goodbye", "kiss", Motion::kWave, 1200, 2400, Tone::kSilly},
    {"cheer_jump", "celebrate", "cheer", Motion::kCheer, 900, 3600, Tone::kNormal},
    {"cheer_twist", "celebrate", "cheer", Motion::kTwist, 900, 3600, Tone::kPlayful},
    {"cheer_clap", "celebrate", "cheer", Motion::kClap, 560, 2800, Tone::kNormal},
    {"alarm_shake", "alarm", "surprised", Motion::kTremble, 220, 2200, Tone::kGentle},
    {"alarm_wave", "alarm", "surprised", Motion::kCheer, 900, 2700, Tone::kGentle},
    {"breathe_guide", "breathe", "relaxed", Motion::kDeepBreathe, 10000, 60000, Tone::kGentle},
    {"breathe_rest", "breathe_rest", "care", Motion::kBreathe, 4200, 12600, Tone::kGentle},
    {"worry_droop", "trouble", "worry", Motion::kDroop, 2800, 5600, Tone::kGentle},
    {"worry_shake", "trouble", "worry", Motion::kShake, 2200, 4400, Tone::kNormal},
    {"busy_bob", "busy", "think", Motion::kBob, 1200, 6000, Tone::kGentle},
    {"busy_step", "busy", "neutral", Motion::kStep, 2000, 6000, Tone::kNormal},
};

float Mix1(float a, float b, float amount) { return a + (b - a) * amount; }
}  // namespace

Pose Pose::Mix(const Pose& a, const Pose& b, float amount) {
    return {Mix1(a.x, b.x, amount),
            Mix1(a.y, b.y, amount),
            Mix1(a.stretch, b.stretch, amount),
            Mix1(a.tilt, b.tilt, amount),
            Mix1(a.arm_left, b.arm_left, amount),
            Mix1(a.arm_right, b.arm_right, amount),
            Mix1(a.prop, b.prop, amount)};
}

Pose Sample(Motion motion, float phase) {
    const Track& track = kTracks[static_cast<size_t>(motion)];
    phase -= std::floor(phase);
    int i = track.count - 1;
    while (i > 0 && track.keys[i].t > phase) {
        i--;
    }
    const Key& from = track.keys[i];
    const Key& to = track.keys[(i + 1) % track.count];
    const float length = (i + 1 == track.count ? 1.0f : to.t) - from.t;
    const float u = length > 0 ? (phase - from.t) / length : 0;
    return Pose::Mix(from.pose, to.pose, u * u * (3 - 2 * u));
}

std::span<const Clip> Clips() { return kClips; }

const Clip* FindClip(const char* name) {
    for (const auto& clip : kClips) {
        if (strcmp(clip.name, name) == 0) {
            return &clip;
        }
    }
    return nullptr;
}

}  // namespace mascot
