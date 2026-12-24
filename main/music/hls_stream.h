#ifndef HLS_STREAM_H
#define HLS_STREAM_H

#include <cstdint>
#include <string>
#include <vector>

namespace music {

struct HlsPlaylist {
    std::string variant;  // Set when this is a master playlist
    uint32_t sequence = 0;
    std::vector<std::string> segments;
    bool ended = false;
};

// `url` is where the playlist came from; addresses in it are made absolute.
HlsPlaylist ParseHls(const std::string& text, const std::string& url);

}  // namespace music

#endif  // HLS_STREAM_H
