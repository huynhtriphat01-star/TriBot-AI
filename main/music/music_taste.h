#ifndef MUSIC_TASTE_H
#define MUSIC_TASTE_H

#include <cstdint>
#include <string>
#include <vector>

#include "music_provider.h"

// What the owner likes to hear, learned on the device from how they listen. It never leaves the
// device by itself.
class MusicTaste {
public:
    static constexpr size_t kMaxEntries = 24;
    static constexpr size_t kMaxText = 3600;  // An NVS string must stay below 4000 bytes

    struct Entry {
        std::string title;
        std::string artist;
        std::string url;      // Empty for a stored song
        int64_t last = 0;
        int64_t before = 0;   // Latest play on an earlier day than `last`
        int plays = 0;
        int score = 0;        // Moving average of how much was heard, -100 to 100
        int opinion = 0;      // 1 liked, -1 disliked, 0 never said
    };

    // `heard` is the share of the track that was played, 0 to 100.
    void Record(const MusicTrack& track, int heard, int64_t now);
    void SetOpinion(const MusicTrack& track, int opinion, int64_t now);
    void Clear() { entries_.clear(); }

    bool IsDisliked(const MusicTrack& track) const;
    // How much the owner likes an artist, -100 to 100; 0 when unknown.
    int ArtistScore(const std::string& artist) const;
    // Drops disliked tracks and moves artists that the owner likes up among near-equal matches.
    void Rank(std::vector<MusicTrack>& tracks) const;

    std::vector<Entry> Favorites() const;
    std::vector<Entry> Yesterday(int64_t now) const;
    const Entry* Last() const;
    const std::vector<Entry>& entries() const { return entries_; }

    std::string Save() const;
    void Load(const std::string& text);

private:
    std::vector<Entry> entries_;

    Entry* Find(const MusicTrack& track);
    Entry& Touch(const MusicTrack& track);
    void Shrink();
};

#endif  // MUSIC_TASTE_H
