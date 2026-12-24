#ifndef CARE_H
#define CARE_H

#include <string>

#include "guided_exercise.h"
#include "mood_journal.h"
#include "user_memory.h"

class TriBotDisplay;

// Everything personal: memories, the mood journal, guided exercises and help in danger. It supports
// everyday self-care and is no therapist. Runs on the main task.
class Care {
public:
    explicit Care(TriBotDisplay* display) : display_(display) {}

    void Start();
    // Returns true when the sentence was dealt with here.
    bool OnUserSpeech(const std::string& text);
    // Once a second. Returns true while the screen belongs to an exercise or to the help numbers.
    bool Tick();
    // Ends an exercise. Returns false when none was running.
    bool Dismiss();

private:
    TriBotDisplay* display_;
    UserMemory memory_;
    MoodJournal journal_;
    GuidedExercise exercise_;
    int waiting_ticks_ = 0;     // Since the exercise was asked for, while the chat goes on
    int help_ticks_ = 0;        // The help numbers stay for this many seconds

    void RegisterMemoryTools();
    void RegisterCareTools();
    void Begin(GuidedExercise::Kind kind, int minutes);
};

#endif  // CARE_H
