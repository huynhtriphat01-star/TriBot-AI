#include "user_memory.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <sstream>

#include "music/music_match.h"

namespace {
constexpr int64_t kDay = 86400;

// Cuts at a character boundary and drops the separators of the stored form.
std::string Clean(std::string text, size_t limit) {
    std::replace_if(
        text.begin(), text.end(), [](char c) { return c == '\t' || c == '\n' || c == '\r'; }, ' ');
    if (text.size() > limit) {
        while (limit > 0 && (static_cast<unsigned char>(text[limit]) & 0xC0) == 0x80) {
            limit--;
        }
        text.resize(limit);
    }
    const size_t first = text.find_first_not_of(' ');
    return first == std::string::npos ? ""
                                      : text.substr(first, text.find_last_not_of(' ') - first + 1);
}

std::set<std::string> Words(const std::string& text) {
    // Words that appear in any question
    static const std::set<std::string> kCommon = {
        "toi", "minh", "la",  "gi",  "cua", "co", "khong", "nao",  "ban", "nho",   "biet",
        "ai",  "o",    "dau", "thi", "ma",  "va", "cho",   "duoc", "bao", "nhieu", "khi"};
    std::istringstream stream(music::Fold(text));
    std::set<std::string> words;
    for (std::string word; stream >> word;) {
        if (kCommon.count(word) == 0) {
            words.insert(word);
        }
    }
    return words;
}
}  // namespace

bool UserMemory::IsSensitive(const std::string& text) {
    int digits = 0;
    for (const char c : text) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            if (++digits >= 9) {
                return true;  // Card, identity, account and phone numbers
            }
        } else if (c != ' ' && c != '-' && c != '.') {
            digits = 0;
        }
    }
    const std::string folded = " " + music::Fold(text) + " ";
    for (const char* word : {"mat khau", "password", "ma pin", "ma otp", "otp", "so the",
                             "can cuoc", "cccd", "cmnd", "so tai khoan", "cvv", "ho chieu"}) {
        if (folded.find(" " + std::string(word) + " ") != std::string::npos) {
            return true;
        }
    }
    return false;
}

UserMemory::Result UserMemory::Remember(const std::string& who, const std::string& topic,
                                        const std::string& text, bool certain, int days,
                                        int64_t now) {
    Entry entry;
    entry.who = Clean(who, 32);
    entry.topic = Clean(topic, 64);
    entry.text = Clean(text, 200);
    if (entry.topic.empty() || entry.text.empty()) {
        return Result::kEmpty;
    }
    if (IsSensitive(entry.topic) || IsSensitive(entry.text)) {
        return Result::kSensitive;
    }
    entry.confidence = certain ? 90 : 50;
    entry.updated = now;
    entry.expires = days > 0 ? now + days * kDay : 0;

    const auto known = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) {
        return music::Fold(e.who) == music::Fold(entry.who) &&
               music::Fold(e.topic) == music::Fold(entry.topic);
    });
    Result result = Result::kSaved;
    if (known != entries_.end()) {
        entry.id = known->id;
        if (music::Fold(known->text) == music::Fold(entry.text)) {
            entry.confidence = std::min(100, std::max(entry.confidence, known->confidence) + 10);
            result = Result::kConfirmed;
        }
        *known = entry;
    } else {
        entry.id = next_id_++;
        entries_.push_back(entry);
    }
    Shrink(now);
    return result;
}

std::vector<UserMemory::Entry> UserMemory::List(int64_t now) const {
    std::vector<Entry> valid;
    std::copy_if(entries_.begin(), entries_.end(), std::back_inserter(valid),
                 [&](const Entry& e) { return e.expires == 0 || e.expires > now; });
    std::stable_sort(valid.begin(), valid.end(),
                     [](const Entry& a, const Entry& b) { return a.updated > b.updated; });
    return valid;
}

std::vector<UserMemory::Entry> UserMemory::Recall(const std::string& question, int64_t now) const {
    const auto wanted = Words(question);
    std::vector<std::pair<int, Entry>> ranked;
    for (const auto& entry : List(now)) {
        const auto topic = Words(entry.topic + " " + entry.who);
        const auto text = Words(entry.text);
        int score = 0;
        for (const auto& word : wanted) {
            score += topic.count(word) ? 200 : text.count(word) ? 100 : 0;
        }
        if (score > 0) {
            ranked.emplace_back(score + entry.confidence, entry);
        }
    }
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<Entry> found;
    for (size_t i = 0; i < ranked.size() && i < 5; i++) {
        found.push_back(ranked[i].second);
    }
    return found;
}

bool UserMemory::Forget(int id) {
    return std::erase_if(entries_, [id](const Entry& e) { return e.id == id; }) > 0;
}

void UserMemory::Shrink(int64_t now) {
    std::erase_if(entries_, [now](const Entry& e) { return e.expires != 0 && e.expires <= now; });
    while (entries_.size() > kMaxEntries || Save().size() > kMaxText) {
        // The least certain goes first, then the oldest, but never what was just told.
        auto worst = entries_.end();
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->updated == now && entries_.size() > 1 && it->id == entries_.back().id) {
                continue;
            }
            if (worst == entries_.end() || std::pair(it->confidence, it->updated) <
                                               std::pair(worst->confidence, worst->updated)) {
                worst = it;
            }
        }
        entries_.erase(worst);
    }
}

std::string UserMemory::Save() const {
    std::string text;
    for (const auto& e : entries_) {
        text += std::to_string(e.id) + '\t' + std::to_string(e.confidence) + '\t' +
                std::to_string(e.updated) + '\t' + std::to_string(e.expires) + '\t' + e.who + '\t' +
                e.topic + '\t' + e.text + '\n';
    }
    return text;
}

void UserMemory::Load(const std::string& text) {
    entries_.clear();
    next_id_ = 1;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        std::vector<std::string> fields;
        for (size_t start = 0; start <= line.size();) {
            const size_t end = std::min(line.find('\t', start), line.size());
            fields.push_back(line.substr(start, end - start));
            start = end + 1;
        }
        if (fields.size() != 7 || fields[5].empty() || fields[6].empty()) {
            continue;
        }
        Entry e;
        e.id = std::atoi(fields[0].c_str());
        e.confidence = std::clamp(std::atoi(fields[1].c_str()), 1, 100);
        e.updated = std::atoll(fields[2].c_str());
        e.expires = std::atoll(fields[3].c_str());
        e.who = fields[4];
        e.topic = fields[5];
        e.text = fields[6];
        if (e.id > 0 && entries_.size() < kMaxEntries) {
            next_id_ = std::max(next_id_, e.id + 1);
            entries_.push_back(std::move(e));
        }
    }
}
