#include "music_taste.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

#include "music_match.h"

namespace {
constexpr int64_t kDay = 86400;

int Value(const MusicTaste::Entry& entry) {
    return entry.score + 100 * entry.opinion + std::min(entry.plays, 20) * 2;
}

std::string Clean(std::string text) {
    std::replace_if(
        text.begin(), text.end(), [](char c) { return c == '\t' || c == '\n' || c == '\r'; }, ' ');
    return text;
}
}  // namespace

MusicTaste::Entry* MusicTaste::Find(const MusicTrack& track) {
    for (auto& entry : entries_) {
        if (music::Fold(entry.title) == music::Fold(track.title) &&
            music::SameArtist(entry.artist, track.artist)) {
            return &entry;
        }
    }
    return nullptr;
}

MusicTaste::Entry& MusicTaste::Touch(const MusicTrack& track) {
    if (Entry* known = Find(track)) {
        known->url = Clean(track.url);
        return *known;
    }
    Entry entry;
    entry.title = Clean(track.title);
    entry.artist = Clean(track.artist);
    entry.url = Clean(track.url);
    entries_.push_back(entry);
    return entries_.back();
}

void MusicTaste::Record(const MusicTrack& track, int heard, int64_t now) {
    Entry& entry = Touch(track);
    // Skipped within the first fifth counts against a song, hearing most of it counts for it.
    const int signal = std::clamp(heard, 0, 100) < 20 ? -60 : std::min(100, heard + 10);
    entry.score = entry.plays == 0 ? signal / 2 : (entry.score * 7 + signal * 3) / 10;
    entry.plays++;
    if (entry.last != 0 && entry.last / kDay != now / kDay) {
        entry.before = entry.last;
    }
    entry.last = now;
    Shrink();
}

void MusicTaste::SetOpinion(const MusicTrack& track, int opinion, int64_t now) {
    Entry& entry = Touch(track);
    entry.opinion = opinion;
    if (entry.last == 0) {
        entry.last = now;
    }
    Shrink();
}

void MusicTaste::Shrink() {
    while (entries_.size() > kMaxEntries || (entries_.size() > 1 && Save().size() > kMaxText)) {
        // Opinions were given on purpose, so they are the last to go. The newest entry stays.
        auto newest =
            std::max_element(entries_.begin(), entries_.end(),
                             [](const Entry& a, const Entry& b) { return a.last < b.last; });
        auto victim = entries_.end();
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it != newest && (victim == entries_.end() ||
                                 std::make_pair(it->opinion != 0, it->last) <
                                     std::make_pair(victim->opinion != 0, victim->last))) {
                victim = it;
            }
        }
        entries_.erase(victim);
    }
}

bool MusicTaste::IsDisliked(const MusicTrack& track) const {
    auto* entry = const_cast<MusicTaste*>(this)->Find(track);
    return entry != nullptr && entry->opinion < 0;
}

int MusicTaste::ArtistScore(const std::string& artist) const {
    int sum = 0;
    int count = 0;
    for (const auto& entry : entries_) {
        if (music::SameArtist(entry.artist, artist)) {
            sum += std::clamp(entry.score + 100 * entry.opinion, -100, 100);
            count++;
        }
    }
    return count == 0 ? 0 : sum / (count + 1);  // One song says less than several
}

void MusicTaste::Rank(std::vector<MusicTrack>& tracks) const {
    std::erase_if(tracks, [&](const MusicTrack& track) { return IsDisliked(track); });
    for (auto& track : tracks) {
        track.score += ArtistScore(track.artist) / 5;
    }
    std::stable_sort(tracks.begin(), tracks.end(),
                     [](const MusicTrack& a, const MusicTrack& b) { return a.score > b.score; });
}

std::vector<MusicTaste::Entry> MusicTaste::Favorites() const {
    std::vector<Entry> result;
    for (const auto& entry : entries_) {
        if (entry.opinion > 0 || (entry.opinion == 0 && entry.score >= 30)) {
            result.push_back(entry);
        }
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const Entry& a, const Entry& b) { return Value(a) > Value(b); });
    return result;
}

std::vector<MusicTaste::Entry> MusicTaste::Yesterday(int64_t now) const {
    const int64_t yesterday = now / kDay - 1;
    std::vector<Entry> result;
    for (const auto& entry : entries_) {
        if (entry.last / kDay == yesterday || entry.before / kDay == yesterday) {
            result.push_back(entry);
        }
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const Entry& a, const Entry& b) { return a.last > b.last; });
    return result;
}

const MusicTaste::Entry* MusicTaste::Last() const {
    auto it = std::max_element(entries_.begin(), entries_.end(),
                               [](const Entry& a, const Entry& b) { return a.last < b.last; });
    return it == entries_.end() ? nullptr : &*it;
}

std::string MusicTaste::Save() const {
    std::ostringstream out;
    for (const auto& entry : entries_) {
        out << entry.last << '\t' << entry.before << '\t' << entry.plays << '\t' << entry.score
            << '\t' << entry.opinion << '\t' << entry.title << '\t' << entry.artist << '\t'
            << entry.url << '\n';
    }
    return out.str();
}

void MusicTaste::Load(const std::string& text) {
    entries_.clear();
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line) && entries_.size() < kMaxEntries;) {
        std::vector<std::string> fields;
        std::istringstream stream(line);
        for (std::string field; std::getline(stream, field, '\t');) {
            fields.push_back(field);
        }
        if (fields.size() < 7 || fields[5].empty()) {
            continue;
        }
        Entry entry;
        entry.last = std::strtoll(fields[0].c_str(), nullptr, 10);
        entry.before = std::strtoll(fields[1].c_str(), nullptr, 10);
        entry.plays = std::max(0, std::atoi(fields[2].c_str()));
        entry.score = std::clamp(std::atoi(fields[3].c_str()), -100, 100);
        entry.opinion = std::clamp(std::atoi(fields[4].c_str()), -1, 1);
        entry.title = fields[5];
        entry.artist = fields[6];
        entry.url = fields.size() > 7 ? fields[7] : "";
        entries_.push_back(entry);
    }
}
