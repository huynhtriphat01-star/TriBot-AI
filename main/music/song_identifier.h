#ifndef SONG_IDENTIFIER_H
#define SONG_IDENTIFIER_H

#include <string>
#include <vector>

#include "music_provider.h"

namespace music {

// Looks up who recorded a song in MusicBrainz, an open database. Fills `known` with real recordings
// of that title, best first. Returns false when the service could not be reached.
bool Identify(const MusicQuery& query, std::vector<MusicTrack>& known);

// Finds what Wikidata says about songs with exactly this title, such as "bài hát của Sơn Tùng
// M-TP". Only descriptions that name a performer are returned. Faster and more reliable than
// Identify().
bool DescribeSong(const std::string& title, std::vector<std::string>& descriptions);

}  // namespace music

#endif  // SONG_IDENTIFIER_H
