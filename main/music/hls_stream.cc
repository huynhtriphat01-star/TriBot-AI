#include "hls_stream.h"

#include <cstdlib>
#include <sstream>

namespace music {
namespace {
std::string Absolute(const std::string& address, const std::string& base) {
    if (address.find("://") != std::string::npos) {
        return address;
    }
    const std::string path = base.substr(0, base.find('?'));
    if (address[0] == '/') {
        return path.substr(0, path.find('/', path.find("://") + 3)) + address;
    }
    return path.substr(0, path.rfind('/') + 1) + address;
}
}  // namespace

HlsPlaylist ParseHls(const std::string& text, const std::string& url) {
    static const std::string kSequence = "#EXT-X-MEDIA-SEQUENCE:";
    HlsPlaylist playlist;
    bool variant_next = false;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        if (line[0] != '#') {
            if (!variant_next) {
                playlist.segments.push_back(Absolute(line, url));
            } else if (playlist.variant.empty()) {
                playlist.variant = Absolute(line, url);
            }
            variant_next = false;
        } else if (line.rfind(kSequence, 0) == 0) {
            playlist.sequence = std::strtoul(line.c_str() + kSequence.size(), nullptr, 10);
        } else if (line.rfind("#EXT-X-STREAM-INF", 0) == 0) {
            variant_next = true;
        } else if (line == "#EXT-X-ENDLIST") {
            playlist.ended = true;
        }
    }
    return playlist;
}

}  // namespace music
