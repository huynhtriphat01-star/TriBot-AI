#include "guided_exercise.h"

#include <algorithm>
#include <iterator>

namespace {
constexpr int kReady = 4;   // Seconds to settle down
constexpr int kBreath = 5;  // In for five counts and out for five, as the NHS describes it
constexpr int kSense = 25;  // For each of the five senses
constexpr const char* kSenses[] = {"Tìm 5 thứ bạn nhìn thấy", "Chạm vào 4 thứ quanh bạn",
                                   "Lắng nghe 3 âm thanh", "Nhận ra 2 mùi hương",
                                   "Để ý 1 vị trong miệng"};
}  // namespace

void GuidedExercise::Start(Kind kind, int minutes) {
    kind_ = kind;
    second_ = 0;
    length_ = kind == Kind::kBreathing ? kReady + std::clamp(minutes, 1, 15) * 60
                                       : kReady + kSense * static_cast<int>(std::size(kSenses));
}

GuidedExercise::Step GuidedExercise::Tick() {
    if (!active()) {
        return {};
    }
    const int second = second_++;
    if (second >= length_) {
        kind_ = Kind::kNone;
        return {"Xong rồi. Bạn thấy thế nào?", true, true};
    }
    if (second < kReady) {
        return {second == 0 ? "Ngồi thoải mái, thả lỏng vai" : "", false, false};
    }
    const int at = second - kReady;
    if (kind_ == Kind::kGrounding) {
        return at % kSense == 0 ? Step{kSenses[at / kSense], true, false} : Step{};
    }
    const int beat = at % (2 * kBreath);
    return {(beat < kBreath ? "Hít vào " : "Thở ra ") + std::to_string(beat % kBreath + 1),
            beat % kBreath == 0, false};
}
