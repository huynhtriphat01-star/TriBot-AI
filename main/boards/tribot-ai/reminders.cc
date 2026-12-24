#include "reminders.h"

#include <algorithm>

namespace {
constexpr int64_t kDay = 24 * 60 * 60;

// Seconds after midnight, or -1.
int ParseClock(const std::string& clock) {
    const size_t colon = clock.find(':');
    if (colon == 0 || colon == std::string::npos || colon > 2 || clock.size() != colon + 3) {
        return -1;
    }
    int parts[2] = {0, 0};
    for (size_t i = 0; i < clock.size(); i++) {
        if (i == colon) {
            continue;
        }
        if (clock[i] < '0' || clock[i] > '9') {
            return -1;
        }
        int& part = parts[i > colon];
        part = part * 10 + (clock[i] - '0');
    }
    return parts[0] < 24 && parts[1] < 60 ? (parts[0] * 60 + parts[1]) * 60 : -1;
}

// Cuts at a character boundary.
std::string Shorten(std::string text, size_t limit) {
    if (text.size() > limit) {
        while (limit > 0 && (static_cast<uint8_t>(text[limit]) & 0xC0) == 0x80) {
            limit--;
        }
        text.resize(limit);
    }
    return text;
}
}  // namespace

int ReminderBook::Add(int64_t now, int minutes, const std::string& clock, bool daily,
                      const std::string& text) {
    if (items_.size() >= kMaxReminders || text.empty() || minutes < 0) {
        return 0;
    }
    int64_t due = now + minutes * 60LL;
    if (minutes == 0) {
        const int seconds = ParseClock(clock);
        if (seconds < 0) {
            return 0;
        }
        due = now - now % kDay + seconds;
        if (due <= now) {
            due += kDay;
        }
    }
    items_.push_back({next_id_, due, daily, Shorten(text, kMaxTextBytes)});
    return next_id_++;
}

bool ReminderBook::Cancel(int id) {
    return std::erase_if(items_, [id](const Reminder& item) { return item.id == id; }) > 0;
}

std::vector<Reminder> ReminderBook::TakeDue(int64_t now) {
    std::vector<Reminder> due;
    for (auto& item : items_) {
        if (item.due > now) {
            continue;
        }
        if (!item.daily || now - item.due <= kGraceSeconds) {
            due.push_back(item);
        }
        if (item.daily) {
            item.due += ((now - item.due) / kDay + 1) * kDay;
        } else {
            item.id = 0;
        }
    }
    std::erase_if(items_, [](const Reminder& item) { return item.id == 0; });
    return due;
}

void ReminderBook::Restore(std::vector<Reminder> items) {
    items_ = std::move(items);
    for (const auto& item : items_) {
        next_id_ = std::max(next_id_, item.id + 1);
    }
}
