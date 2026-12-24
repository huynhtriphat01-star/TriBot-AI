#ifndef REMINDERS_H
#define REMINDERS_H

#include <cstdint>
#include <string>
#include <vector>

struct Reminder {
    int id = 0;
    int64_t due = 0;  // Seconds, in the same local-time clock the firmware keeps
    bool daily = false;
    std::string text;
};

// The list of reminders and alarms. No hardware or clock access, so it can be tested on a computer.
class ReminderBook {
public:
    static constexpr size_t kMaxReminders = 15;
    static constexpr size_t kMaxTextBytes = 120;
    static constexpr int64_t kGraceSeconds = 10 * 60;

    // Due after `minutes`, or at the next `clock` ("HH:MM") when minutes is 0. Returns the id, 0 if
    // invalid.
    int Add(int64_t now, int minutes, const std::string& clock, bool daily,
            const std::string& text);
    bool Cancel(int id);
    // Removes and returns what is due. Daily entries move on to their next day; one that was missed
    // by more than the grace period, for example while switched off, is skipped.
    std::vector<Reminder> TakeDue(int64_t now);

    const std::vector<Reminder>& items() const { return items_; }
    void Restore(std::vector<Reminder> items);

private:
    std::vector<Reminder> items_;
    int next_id_ = 1;
};

#endif  // REMINDERS_H
