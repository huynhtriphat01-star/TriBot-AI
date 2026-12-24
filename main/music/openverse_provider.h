#ifndef OPENVERSE_PROVIDER_H
#define OPENVERSE_PROVIDER_H

#include <string>
#include <vector>

#include "music_provider.h"

// Full Creative Commons tracks for an occasion, found through Openverse, which needs no key but
// allows only ten searches a day. Results are therefore kept until the next restart.
class OpenverseMoods {
public:
    // `mood` is focus, sleep, workout, happy, sad or relax. Returns false for any other word or when
    // the service cannot be reached.
    bool Find(const std::string& mood, std::vector<MusicTrack>& tracks);

private:
    struct Shelf {
        std::string mood;
        std::vector<MusicTrack> tracks;
    };
    std::vector<Shelf> shelves_;
};

#endif  // OPENVERSE_PROVIDER_H
