#ifndef MUSIC_MATCH_H
#define MUSIC_MATCH_H

#include <string>
#include <vector>

#include "music_provider.h"

namespace music {

// Lower case, without Vietnamese diacritics or punctuation, words separated by one space.
std::string Fold(const std::string& text);

// Whether two credits name the same artist: spelling variants and stage names (J97, Jack - J97) are
// equal, and one artist matches a credit that lists several ("Jack, K-ICM").
bool SameArtist(const std::string& left, const std::string& right);
// The usual spelling of one artist's name. Names are equal when their keys are.
std::string ArtistKey(const std::string& name);
// Whether this is a stage name from the built-in alias list. Any other artist still works; the list
// only helps where speech recognition or habit gives an artist several names.
bool IsKnownArtist(const std::string& name);

// Whether a description in Vietnamese or English is about a song and says who performs it.
bool IsSongCredit(const std::string& description);
// Whether that description names this artist.
bool CreditNames(const std::string& description, const std::string& artist);

// Scores how well an upload answers the query, or returns 0 to reject it. Rejected are other songs,
// remixes and covers that were not asked for, and songs uploaded by someone other than the artist.
int Match(const MusicQuery& query, const std::string& title, const std::string& uploader);

// Returns the word at which a spoken sentence asks to play this title, or -1. One slightly misheard
// word is allowed. Talking about the song, or asking a question about it, is not a request.
int FindRequest(const std::string& speech, const std::string& title);

}  // namespace music

#endif  // MUSIC_MATCH_H
