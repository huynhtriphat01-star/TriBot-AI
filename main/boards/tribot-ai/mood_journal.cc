#include "mood_journal.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace {
constexpr size_t kMaxNote = 120;

std::string Clean(std::string text) {
    std::replace_if(
        text.begin(), text.end(), [](char c) { return c == '\t' || c == '\n' || c == '\r'; }, ' ');
    size_t limit = kMaxNote;
    if (text.size() > limit) {
        while (limit > 0 && (static_cast<unsigned char>(text[limit]) & 0xC0) == 0x80) {
            limit--;
        }
        text.resize(limit);
    }
    return text;
}
}  // namespace

void MoodJournal::Allow(bool allowed) {
    allowed_ = allowed;
    if (!allowed) {
        entries_.clear();
    }
}

int MoodJournal::Add(int mood, const std::string& note, int64_t now) {
    if (!allowed_ || mood < 1 || mood > 5) {
        return 0;
    }
    const int id = next_id_++;
    entries_.push_back({id, now, mood, Clean(note)});
    while (entries_.size() > kMaxEntries || Save().size() > kMaxText) {
        entries_.erase(entries_.begin());
    }
    return id;
}

bool MoodJournal::Edit(int id, int mood, const std::string& note) {
    const auto it =
        std::find_if(entries_.begin(), entries_.end(), [id](const Entry& e) { return e.id == id; });
    if (it == entries_.end() || mood < 1 || mood > 5) {
        return false;
    }
    it->mood = mood;
    it->note = Clean(note);
    return true;
}

bool MoodJournal::Remove(int id) {
    return std::erase_if(entries_, [id](const Entry& e) { return e.id == id; }) > 0;
}

std::string MoodJournal::Save() const {
    std::string text = allowed_ ? "allowed\n" : "";
    for (const auto& e : entries_) {
        text += std::to_string(e.id) + '\t' + std::to_string(e.time) + '\t' +
                std::to_string(e.mood) + '\t' + e.note + '\n';
    }
    return text;
}

void MoodJournal::Load(const std::string& text) {
    entries_.clear();
    next_id_ = 1;
    std::istringstream lines(text);
    std::string line;
    allowed_ = std::getline(lines, line) && line == "allowed";
    while (allowed_ && std::getline(lines, line)) {
        const size_t a = line.find('\t');
        const size_t b = a == std::string::npos ? a : line.find('\t', a + 1);
        const size_t c = b == std::string::npos ? b : line.find('\t', b + 1);
        if (c == std::string::npos) {
            continue;
        }
        Entry e{std::atoi(line.c_str()), std::atoll(line.c_str() + a + 1),
                std::atoi(line.c_str() + b + 1), line.substr(c + 1)};
        if (e.id > 0 && e.mood >= 1 && e.mood <= 5 && entries_.size() < kMaxEntries) {
            next_id_ = std::max(next_id_, e.id + 1);
            entries_.push_back(std::move(e));
        }
    }
}
