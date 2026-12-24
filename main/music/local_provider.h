#ifndef LOCAL_PROVIDER_H
#define LOCAL_PROVIDER_H

#include <esp_partition.h>

#include "music_provider.h"

// The owner's own MP3 or Ogg Opus files, stored in the "songs" flash partition by
// scripts/pack_songs.py:
//   "TRISONG1", uint32 index size, JSON index [{"title","artist","offset","size","seconds"}], files
class LocalProvider : public MusicProvider {
public:
    LocalProvider();
    const char* name() const override { return "On-device library"; }
    bool Search(const MusicQuery& query, std::vector<MusicTrack>& tracks) override;
    void FindMentioned(const std::string& speech, std::vector<MusicTrack>& tracks) override;
    std::vector<MusicTrack> Library() const override { return songs_; }

private:
    void AppendRest(std::vector<MusicTrack>& tracks) const;
    std::vector<MusicTrack> songs_;
    esp_partition_mmap_handle_t mapping_ = 0;
};

#endif  // LOCAL_PROVIDER_H
