#ifndef MUSIC_INTENT_H
#define MUSIC_INTENT_H

#include <string>

namespace music {

struct Intent {
    enum class Kind {
        kNone,
        kSong,       // song, and artist when named
        kArtist,     // artist
        kNewest,     // artist
        kFavorites,
        kLast,
        kYesterday,
        kTrending,
        kRadio,
        kMood,       // mood: focus, sleep, workout, happy, sad or relax
        kSurprise,
        kSameArtist,
        kLike,
        kDislike,
        kForget,
    };
    Kind kind = Kind::kNone;
    std::string song;  // As spoken, with diacritics
    std::string artist;
    std::string mood;
    bool any = false;  // kSurprise: the user left the choice to the robot in so many words
};

// Understands a spoken Vietnamese music request, with or without diacritics. Returns kNone for
// anything that is not clearly a request, such as a question or a refusal.
Intent ParseIntent(const std::string& speech);

enum class Command { kNone, kPause, kStop, kResume, kNext, kPrevious, kLouder, kQuieter };
// Understands how to handle music that is playing already. Long sentences and refusals give kNone.
Command ParseCommand(const std::string& speech);

}  // namespace music

#endif  // MUSIC_INTENT_H
