#ifndef SONG_IDENTIFIER_H
#define SONG_IDENTIFIER_H

#include <string>
#include <vector>

#include "music_provider.h"

namespace music {

// Looks up who recorded a song in MusicBrainz, an open database. Fills `known` with real recordings
// of that title, best first. Returns false when the service could not be reached.
bool Identify(const MusicQuery& query, std::vector<MusicTrack>& known);

}  // namespace music

#endif  // SONG_IDENTIFIER_H
