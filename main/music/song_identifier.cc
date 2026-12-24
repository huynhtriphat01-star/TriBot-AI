#include "song_identifier.h"

#include <cJSON.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <algorithm>

#include "cjson_utils.h"
#include "music_http.h"
#include "music_match.h"

namespace music {
namespace {
std::string Quoted(std::string text) {
    std::replace_if(text.begin(), text.end(), [](char c) { return c == '"' || c == '\\'; }, ' ');
    return "\"" + text + "\"";
}
}  // namespace

bool DescribeSong(const std::string& title, std::vector<std::string>& descriptions) {
    const std::string url =
        "https://www.wikidata.org/w/api.php?action=wbsearchentities&format=json&type=item&limit=10&"
        "language=vi&uselang=vi&search=" +
        UrlEncode(title);
    auto http = OpenUrl(url, 0, 5000);
    if (!http) {
        return false;
    }
    const std::string body = http->ReadAll();
    Recycle(std::move(http), url);
    CJsonUniquePtr root(cJSON_ParseWithLength(body.data(), body.size()));
    const cJSON* item = nullptr;
    cJSON_ArrayForEach (item, cJSON_GetObjectItem(root.get(), "search")) {
        const cJSON* label = cJSON_GetObjectItem(item, "label");
        const cJSON* text = cJSON_GetObjectItem(item, "description");
        if (cJSON_IsString(label) && cJSON_IsString(text) &&
            Fold(label->valuestring) == Fold(title) && IsSongCredit(text->valuestring)) {
            descriptions.push_back(text->valuestring);
        }
    }
    return true;
}

bool Identify(const MusicQuery& query, std::vector<MusicTrack>& known) {
    std::string search = "recording:" + Quoted(query.song);
    if (!query.artist.empty()) {
        search += " AND artist:" + Quoted(query.artist);
    }
    const std::string url =
        "https://musicbrainz.org/ws/2/recording?fmt=json&limit=5&query=" + UrlEncode(search);
    // The service often turns a request away when it is busy, and allows one a second.
    constexpr int kTimeoutMs = 5000;
    const TickType_t start = xTaskGetTickCount();
    auto http = OpenUrl(url, 0, kTimeoutMs);
    while (!http && xTaskGetTickCount() - start < pdMS_TO_TICKS(8000)) {
        vTaskDelay(pdMS_TO_TICKS(1200));
        http = OpenUrl(url, 0, kTimeoutMs);
    }
    if (!http) {
        return false;
    }
    const std::string body = http->ReadAll();
    Recycle(std::move(http), url);
    CJsonUniquePtr root(cJSON_ParseWithLength(body.data(), body.size()));
    const cJSON* recordings = cJSON_GetObjectItem(root.get(), "recordings");
    if (!cJSON_IsArray(recordings)) {
        return false;
    }
    const cJSON* item = nullptr;
    cJSON_ArrayForEach (item, recordings) {
        MusicTrack track;
        auto title = cJSON_GetObjectItem(item, "title");
        track.title = cJSON_IsString(title) ? title->valuestring : "";
        const cJSON* credit = nullptr;
        cJSON_ArrayForEach (credit, cJSON_GetObjectItem(item, "artist-credit")) {
            auto name = cJSON_GetObjectItem(credit, "name");
            if (cJSON_IsString(name)) {
                track.artist += (track.artist.empty() ? "" : ", ") + std::string(name->valuestring);
            }
        }
        // Another song may contain the same words, so nothing but the title itself counts.
        const bool same = Fold(track.title) == Fold(query.song);
        track.score = track.artist.empty() || !same ? 0 : 100;
        if (track.score > 0) {
            known.push_back(std::move(track));
        }
    }
    return true;
}

}  // namespace music
