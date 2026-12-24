#include "openverse_provider.h"

#include <esp_random.h>
#include <cJSON.h>
#include <algorithm>

#include "cjson_utils.h"
#include "music_http.h"

namespace {
std::string Text(const cJSON* object, const char* key) {
    auto item = cJSON_GetObjectItem(object, key);
    return cJSON_IsString(item) ? item->valuestring : "";
}

const char* SearchWords(const std::string& mood) {
    static const struct {
        const char* mood;
        const char* words;
    } kMoods[] = {
        {"focus", "lofi study"},   {"sleep", "sleep ambient"}, {"workout", "energetic workout"},
        {"happy", "happy upbeat"}, {"sad", "sad piano"},       {"relax", "relaxing calm"}};
    for (const auto& entry : kMoods) {
        if (mood == entry.mood) {
            return entry.words;
        }
    }
    return nullptr;
}
}  // namespace

bool OpenverseMoods::Find(const std::string& mood, std::vector<MusicTrack>& tracks) {
    const char* words = SearchWords(mood);
    if (words == nullptr) {
        return false;
    }
    auto shelf = std::find_if(shelves_.begin(), shelves_.end(),
                              [&](const Shelf& s) { return s.mood == mood; });
    if (shelf == shelves_.end()) {
        auto http = music::OpenUrl(
            "https://api.openverse.org/v1/audio/?category=music&source=jamendo&page_size=20&q=" +
            music::UrlEncode(words));
        if (!http) {
            return false;
        }
        const std::string body = http->ReadAll();
        http->Close();
        CJsonUniquePtr root(cJSON_ParseWithLength(body.data(), body.size()));
        Shelf found{mood, {}};
        const cJSON* item = nullptr;
        cJSON_ArrayForEach (item, cJSON_GetObjectItem(root.get(), "results")) {
            MusicTrack track;
            track.title = Text(item, "title");
            track.artist = Text(item, "creator");
            track.url = Text(item, "url");
            auto duration = cJSON_GetObjectItem(item, "duration");
            track.duration_s = cJSON_IsNumber(duration) ? duration->valueint / 1000 : 0;
            if (!track.title.empty() && track.url.rfind("https://", 0) == 0 &&
                track.duration_s >= 60 && track.duration_s <= 1200) {
                found.tracks.push_back(std::move(track));
            }
        }
        if (found.tracks.empty()) {
            return false;
        }
        shelves_.push_back(std::move(found));
        shelf = shelves_.end() - 1;
    }
    tracks = shelf->tracks;
    for (size_t i = tracks.size(); i > 1; i--) {
        std::swap(tracks[i - 1], tracks[esp_random() % i]);
    }
    return true;
}
