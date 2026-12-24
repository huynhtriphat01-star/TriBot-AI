#ifndef USER_MEMORY_H
#define USER_MEMORY_H

#include <cstdint>
#include <string>
#include <vector>

// What people told the robot about themselves. Kept on the device, small enough for NVS, and always
// open to its owner: every entry can be listed, changed and erased.
class UserMemory {
public:
    static constexpr size_t kMaxEntries = 48;
    static constexpr size_t kMaxText = 3600;  // Bytes of Save()

    enum class Result { kSaved, kConfirmed, kSensitive, kEmpty };

    struct Entry {
        int id = 0;
        std::string who;     // Empty for the owner
        std::string topic;   // "món ăn yêu thích"
        std::string text;    // "phở bò"
        int confidence = 0;  // 1-100. Guesses start low and rise when they are heard again.
        int64_t updated = 0;
        int64_t expires = 0;  // 0 for never
    };

    // One text per person and topic: a new text replaces the old one, the same text confirms it.
    Result Remember(const std::string& who, const std::string& topic, const std::string& text,
                    bool certain, int days, int64_t now);
    // The entries that share words with the question, best first.
    std::vector<Entry> Recall(const std::string& question, int64_t now) const;
    // Every entry that has not expired, newest first.
    std::vector<Entry> List(int64_t now) const;
    bool Forget(int id);
    void Clear() { entries_.clear(); }

    std::string Save() const;
    void Load(const std::string& text);

    // Passwords, codes, card and identity numbers are never stored.
    static bool IsSensitive(const std::string& text);

private:
    std::vector<Entry> entries_;
    int next_id_ = 1;

    void Shrink(int64_t now);
};

#endif  // USER_MEMORY_H
