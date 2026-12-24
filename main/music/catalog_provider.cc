#include "catalog_provider.h"

#include <cJSON.h>
#include <algorithm>
#include <mutex>

#include "cjson_utils.h"
#include "music_http.h"
#include "music_match.h"
#include "settings.h"

namespace {
// Kept in memory, because searches run on a task that may not call the flash driver.
std::mutex url_mutex;
std::string catalog_url;
}  // namespace

CatalogProvider::CatalogProvider() {
    catalog_url = Settings("music", false).GetString("catalog_url");
}

void CatalogProvider::SetUrl(const std::string& url) {
    Settings("music", true).SetString("catalog_url", url);
    std::lock_guard<std::mutex> lock(url_mutex);
    catalog_url = url;
}

bool CatalogProvider::Search(const MusicQuery& query, std::vector<MusicTrack>& tracks) {
    std::string url;
    {
        std::lock_guard<std::mutex> lock(url_mutex);
        url = catalog_url;
    }
    if (url.empty()) {
        return true;
    }
    auto http = music::OpenUrl(url);
    if (!http) {
        return false;
    }
    const std::string body = http->ReadAll();
    http->Close();
    CJsonUniquePtr root(cJSON_ParseWithLength(body.data(), body.size()));
    if (!cJSON_IsArray(root.get())) {
        return false;
    }
    const cJSON* item = nullptr;
    cJSON_ArrayForEach (item, root.get()) {
        auto title = cJSON_GetObjectItem(item, "title");
        auto artist = cJSON_GetObjectItem(item, "artist");
        auto link = cJSON_GetObjectItem(item, "url");
        if (!cJSON_IsString(title) || !cJSON_IsString(artist) || !cJSON_IsString(link)) {
            continue;
        }
        MusicTrack track{title->valuestring, artist->valuestring, link->valuestring};
        track.score = music::Match(query, track.title, track.artist);
        if (track.score > 0) {
            tracks.push_back(std::move(track));
        }
    }
    std::stable_sort(tracks.begin(), tracks.end(),
                     [](const MusicTrack& a, const MusicTrack& b) { return a.score > b.score; });
    return true;
}
