#ifndef AUDIUS_PROVIDER_H
#define AUDIUS_PROVIDER_H

#include "music_provider.h"

// Audius: free public API, full tracks licensed to players under the Audius Open Music License.
class AudiusProvider : public MusicProvider {
public:
    const char* name() const override { return "Audius"; }
    bool Search(const MusicQuery& query, std::vector<MusicTrack>& tracks) override;
};

// This week's most played tracks on Audius.
bool AudiusTrending(std::vector<MusicTrack>& tracks);

#endif  // AUDIUS_PROVIDER_H
