#include "bond.h"

#include <algorithm>
#include <iterator>

namespace {
constexpr int64_t kDay = 24 * 60 * 60;
constexpr int kDailyLimit = 40;
constexpr int kLevelPoints[] = {0, 20, 80, 200, 500, 1000};
constexpr const char* kLevelNames[] = {"mới quen", "bạn mới", "bạn thân", "bạn rất thân", "tri kỷ", "gia đình"};
}  // namespace

void Bond::Restore(const State& state, int64_t now) {
    state_ = state;
    awake_since_ = now;
}

bool Bond::OnTalk(int64_t now) {
    const int before = level();
    const int32_t day = static_cast<int32_t>(now / kDay);
    if (state_.first_day == 0) {
        state_.first_day = day;
    }
    if (day != state_.last_day) {
        state_.streak = day == state_.last_day + 1 ? state_.streak + 1 : 1;
        state_.last_day = day;
        state_.today = 0;
    }
    if (state_.today < kDailyLimit) {
        state_.today++;
        state_.points++;
    }
    last_talk_ = now;
    return level() > before;
}

Bond::Mood Bond::GetMood(int64_t now) const {
    const int hour = static_cast<int>(now % kDay / 3600);
    const int64_t quiet = now - std::max(last_talk_, awake_since_);
    if (last_talk_ != 0 && now - last_talk_ < 10 * 60) {
        return Mood::kHappy;
    }
    if (hour >= 22 || hour < 6) {
        return Mood::kSleepy;
    }
    return quiet > 4 * 3600 ? Mood::kLonely : Mood::kCalm;
}

int Bond::level() const {
    int level = 0;
    while (level + 1 < static_cast<int>(std::size(kLevelPoints)) && state_.points >= kLevelPoints[level + 1]) {
        level++;
    }
    return level;
}

const char* Bond::level_name() const { return kLevelNames[level()]; }

int Bond::DaysTogether(int64_t now) const {
    return state_.first_day == 0 ? 0 : static_cast<int>(now / kDay) - state_.first_day + 1;
}
