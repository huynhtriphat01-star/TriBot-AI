#ifndef MUSIC_PROVIDER_H
#define MUSIC_PROVIDER_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct MusicTrack {
    std::string title;
    std::string artist;
    std::string url;                // Must answer with a full-length MP3, redirects allowed
    const uint8_t* data = nullptr;  // Or the MP3 itself, valid for the life of the program
    size_t size = 0;
    int duration_s = 0;
    int score = 0;         // Higher is a better match
    bool trusted = false;  // The source vouches that this account is the artist
    bool live = false;     // A radio station: `url` is an HLS playlist of AAC segments
};

struct MusicQuery {
    std::string song;
    std::string artist;   // Empty when the user named none
    bool newest = false;  // The latest release first
};

// A source of music. Implementations return only tracks that they may legally stream in full and
// that match the query, best first. Search() blocks and may use the network.
class MusicProvider {
public:
    virtual ~MusicProvider() = default;
    virtual const char* name() const = 0;
    // Returns false when the source could not be reached, as opposed to having no match.
    virtual bool Search(const MusicQuery& query, std::vector<MusicTrack>& tracks) = 0;
    // Finds tracks that a whole spoken sentence asks to play. Runs on the main task, so only
    // sources that answer without the network implement it.
    virtual void FindMentioned(const std::string& speech, std::vector<MusicTrack>& tracks) {
        (void)speech;
        (void)tracks;
    }
    // Everything the source holds, when that is known without the network.
    virtual std::vector<MusicTrack> Library() const { return {}; }
};

#endif  // MUSIC_PROVIDER_H
