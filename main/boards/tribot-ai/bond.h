#ifndef BOND_H
#define BOND_H

#include <cstdint>

// The robot's feelings toward its owner. They grow with conversation and follow the time of day.
class Bond {
public:
    enum class Mood { kCalm, kHappy, kLonely, kSleepy };

    struct State {
        int32_t points = 0;
        int32_t first_day = 0;
        int32_t last_day = 0;
        int32_t streak = 0;  // Days in a row with a conversation
        int32_t today = 0;   // Points earned today
    };

    // Counts one sentence from the user. Returns true when the friendship reached a new level.
    bool OnTalk(int64_t now);
    Mood GetMood(int64_t now) const;
    int level() const;
    const char* level_name() const;
    int DaysTogether(int64_t now) const;

    const State& state() const { return state_; }
    // `now` counts as the last contact, so that switching on does not start with loneliness.
    void Restore(const State& state, int64_t now);

private:
    State state_;
    int64_t last_talk_ = 0;
    int64_t awake_since_ = 0;
};

#endif  // BOND_H
