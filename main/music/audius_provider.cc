#include "audius_provider.h"

#include <cJSON.h>
#include <algorithm>

#include "cjson_utils.h"
#include "music_http.h"
#include "music_match.h"

namespace {
constexpr char kApi[] = "https://api.audius.co/v1/tracks/";
constexpr char kUsers[] = "https://api.audius.co/v1/users/";
constexpr char kApp[] = "app_name=esp32-voice-assistant";

std::string Text(const cJSON* object, const char* key) {
    auto item = cJSON_GetObjectItem(object, key);
    return cJSON_IsString(item) ? item->valuestring : "";
}

bool Fetch(const std::string& url, const MusicQuery& query, std::vector<MusicTrack>& tracks);

bool Request(const std::string& words, const MusicQuery& query, std::vector<MusicTrack>& tracks) {
    return Fetch(std::string(kApi) + "search?" + kApp + "&limit=8&query=" + music::UrlEncode(words),
                 query, tracks);
}

// The verified account of an artist, or empty.
bool FindArtist(const std::string& artist, std::string& id) {
    const std::string url =
        std::string(kUsers) + "search?" + kApp + "&limit=4&query=" + music::UrlEncode(artist);
    auto http = music::OpenUrl(url);
    if (!http) {
        return false;
    }
    const std::string body = http->ReadAll();
    music::Recycle(std::move(http), url);
    CJsonUniquePtr root(cJSON_ParseWithLength(body.data(), body.size()));
    const cJSON* user = nullptr;
    cJSON_ArrayForEach (user, cJSON_GetObjectItem(root.get(), "data")) {
        if (cJSON_IsTrue(cJSON_GetObjectItem(user, "is_verified")) &&
            music::Fold(Text(user, "name")) == music::Fold(artist)) {
            id = Text(user, "id");
            break;
        }
    }
    return true;
}

bool Fetch(const std::string& url, const MusicQuery& query, std::vector<MusicTrack>& tracks) {
    auto http = music::OpenUrl(url);
    if (!http) {
        return false;
    }
    const std::string body = http->ReadAll();
    music::Recycle(std::move(http), url);
    CJsonUniquePtr root(cJSON_ParseWithLength(body.data(), body.size()));
    const cJSON* data = cJSON_GetObjectItem(root.get(), "data");
    if (!cJSON_IsArray(data)) {
        return false;
    }
    const cJSON* item = nullptr;
    cJSON_ArrayForEach (item, data) {
        const cJSON* user = cJSON_GetObjectItem(item, "user");
        const std::string id = Text(item, "id");
        MusicTrack track;
        track.title = Text(item, "title");
        track.artist = Text(user, "name");
        auto duration = cJSON_GetObjectItem(item, "duration");
        track.duration_s = cJSON_IsNumber(duration) ? duration->valueint : 0;
        const bool playable = !cJSON_IsFalse(cJSON_GetObjectItem(item, "is_streamable")) &&
                              !cJSON_IsTrue(cJSON_GetObjectItem(item, "is_stream_gated"));
        const bool declared_cover = !Text(item, "cover_original_song_title").empty() ||
                                    !Text(item, "cover_original_artist").empty();
        // Longer uploads are compilations and shorter ones are snippets.
        if (id.empty() || !playable || declared_cover || track.duration_s < 60 ||
            track.duration_s > 900) {
            continue;
        }
        const bool chart = query.song.empty() && query.artist.empty();
        track.score = chart ? 50 : music::Match(query, track.title, track.artist);
        if (track.score == 0) {
            continue;
        }
        track.trusted = cJSON_IsTrue(cJSON_GetObjectItem(user, "is_verified"));
        if (track.trusted) {
            track.score += 30;
        }
        track.url = std::string(kApi) + id + "/stream?" + kApp;
        const bool known = std::any_of(tracks.begin(), tracks.end(), [&](const MusicTrack& other) {
            return other.url == track.url;
        });
        if (!known) {
            tracks.push_back(std::move(track));
        }
    }
    return true;
}
}  // namespace

bool AudiusProvider::Search(const MusicQuery& query, std::vector<MusicTrack>& tracks) {
    if (query.song.empty()) {
        std::string id;
        if (!FindArtist(query.artist, id)) {
            return false;
        }
        // Without a verified account there is no telling whose recordings these are.
        return id.empty() || Fetch(std::string(kUsers) + id + "/tracks?" + kApp +
                                       "&limit=15&sort=" + (query.newest ? "date" : "plays"),
                                   query, tracks);
    }
    std::string words = query.song;
    if (!query.artist.empty()) {
        words += (words.empty() ? "" : " ") + query.artist;
    }
    bool reached = Request(words, query, tracks);
    if (reached && tracks.empty()) {
        // Many uploads are titled without diacritics.
        reached = Request(music::Fold(words), query, tracks);
    }
    std::stable_sort(tracks.begin(), tracks.end(),
                     [](const MusicTrack& a, const MusicTrack& b) { return a.score > b.score; });
    return reached;
}

bool AudiusTrending(std::vector<MusicTrack>& tracks) {
    // No query: the chart itself is the answer.
    return Fetch(std::string(kApi) + "trending?" + kApp + "&limit=12&time=week", {}, tracks);
}
