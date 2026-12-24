#ifndef CATALOG_PROVIDER_H
#define CATALOG_PROVIDER_H

#include "music_provider.h"

// The owner's own MP3 files, listed in a JSON file at a URL kept in settings:
//   [{"title": "...", "artist": "...", "url": "https://.../song.mp3"}]
class CatalogProvider : public MusicProvider {
public:
    CatalogProvider();
    const char* name() const override { return "Catalog"; }
    bool Search(const MusicQuery& query, std::vector<MusicTrack>& tracks) override;
    static void SetUrl(const std::string& url);
};

#endif  // CATALOG_PROVIDER_H
