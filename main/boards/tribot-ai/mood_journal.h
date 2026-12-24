#ifndef MOOD_JOURNAL_H
#define MOOD_JOURNAL_H

#include <cstdint>
#include <string>
#include <vector>

// The owner's own notes about their mood, as they said it. Nothing here is guessed from the voice.
// Stays empty until the owner agrees, and withdrawing the agreement erases it.
class MoodJournal {
public:
    static constexpr size_t kMaxEntries = 60;
    static constexpr size_t kMaxText = 3600;

    struct Entry {
        int id = 0;
        int64_t time = 0;
        int mood = 3;  // 1 very bad to 5 very good
        std::string note;
    };

    bool allowed() const { return allowed_; }
    void Allow(bool allowed);
    // Returns the id, or 0 when not allowed or out of range.
    int Add(int mood, const std::string& note, int64_t now);
    bool Edit(int id, int mood, const std::string& note);
    bool Remove(int id);
    void Clear() { entries_.clear(); }
    const std::vector<Entry>& entries() const { return entries_; }

    std::string Save() const;
    void Load(const std::string& text);

private:
    bool allowed_ = false;
    std::vector<Entry> entries_;
    int next_id_ = 1;
};

#endif  // MOOD_JOURNAL_H
