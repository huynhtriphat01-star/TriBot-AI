#ifndef GUIDED_EXERCISE_H
#define GUIDED_EXERCISE_H

#include <string>

// A breathing or grounding exercise shown on the screen, one step a second.
class GuidedExercise {
public:
    enum class Kind { kNone, kBreathing, kGrounding };

    struct Step {
        std::string text;    // Empty when the screen stays as it is
        bool cue = false;    // Play a soft sound: the next movement begins
        bool ended = false;
    };

    // `minutes` applies to breathing only.
    void Start(Kind kind, int minutes);
    void Stop() { kind_ = Kind::kNone; }
    bool active() const { return kind_ != Kind::kNone; }
    bool breathing() const { return kind_ == Kind::kBreathing; }
    Step Tick();

private:
    Kind kind_ = Kind::kNone;
    int second_ = 0;
    int length_ = 0;
};

#endif  // GUIDED_EXERCISE_H
