#ifndef COMPANION_H
#define COMPANION_H

#include <string>

#include "bond.h"
#include "care.h"
#include "reminders.h"

class TriBotDisplay;

// What makes TriBot more than a chatbot: reminders, focus sessions, weather and a friendship with
// its owner. Everything runs on the main task.
class Companion {
public:
    explicit Companion(TriBotDisplay* display) : display_(display), care_(display) {}

    void Start();
    // Returns true when the sentence was dealt with here.
    bool OnUserSpeech(const std::string& text);
    // Silences a ringing alarm or ends an exercise. Returns false when there was neither.
    bool Dismiss();

private:
    TriBotDisplay* display_;
    ReminderBook reminders_;
    Bond bond_;
    Care care_;
    bool loaded_ = false;
    bool bond_dirty_ = false;
    uint32_t ticks_ = 0;

    // The alarm that is ringing now
    bool ringing_ = false;
    int ring_ticks_ = 0;
    std::string ring_text_;

    // Focus session
    int64_t phase_end_ = 0;  // 0 when none is running
    bool resting_ = false;
    int focus_minutes_ = 0;
    int break_minutes_ = 0;
    int rounds_left_ = 0;

    void RegisterTools();
    void Load(int64_t now);
    void Tick();
    void TickAlarm();
    void TickFocus(int64_t now);
    void Ring(const std::string& text);
    void StopRinging();
    void SaveReminders();
    void SaveBond();
    std::string ListReminders(int64_t now) const;
    std::string DescribeFocus(int64_t now) const;
    std::string DescribeBond(int64_t now) const;
};

#endif  // COMPANION_H
