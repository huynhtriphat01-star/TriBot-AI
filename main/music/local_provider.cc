#include "local_provider.h"

#include <esp_log.h>
#include <cJSON.h>
#include <algorithm>
#include <cstring>

#include "cjson_utils.h"
#include "music_match.h"

#define TAG "LocalProvider"

LocalProvider::LocalProvider() {
    static constexpr char kMagic[] = "TRISONG1";
    static constexpr size_t kHeader = 12;
    auto partition =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "songs");
    if (partition == nullptr) {
        return;
    }
    // Mapped, because the player's stack is in PSRAM and may not call the flash driver.
    const void* mapped = nullptr;
    if (esp_partition_mmap(partition, 0, partition->size, ESP_PARTITION_MMAP_DATA, &mapped,
                           &mapping_) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to map the songs partition");
        return;
    }
    const auto* base = static_cast<const uint8_t*>(mapped);
    uint32_t index_size = 0;
    memcpy(&index_size, base + 8, sizeof(index_size));
    if (memcmp(base, kMagic, 8) != 0 || index_size > partition->size - kHeader) {
        ESP_LOGI(TAG, "No songs stored");
        return;
    }
    CJsonUniquePtr root(
        cJSON_ParseWithLength(reinterpret_cast<const char*>(base) + kHeader, index_size));
    const cJSON* item = nullptr;
    cJSON_ArrayForEach (item, root.get()) {
        auto title = cJSON_GetObjectItem(item, "title");
        auto artist = cJSON_GetObjectItem(item, "artist");
        auto offset = cJSON_GetObjectItem(item, "offset");
        auto size = cJSON_GetObjectItem(item, "size");
        if (!cJSON_IsString(title) || !cJSON_IsString(artist) || !cJSON_IsNumber(offset) ||
            !cJSON_IsNumber(size) || offset->valuedouble < 0 || size->valuedouble <= 0 ||
            offset->valuedouble + size->valuedouble > partition->size) {
            ESP_LOGW(TAG, "Skipping an invalid entry");
            continue;
        }
        MusicTrack track;
        track.title = title->valuestring;
        track.artist = artist->valuestring;
        track.data = base + static_cast<size_t>(offset->valuedouble);
        track.size = static_cast<size_t>(size->valuedouble);
        auto seconds = cJSON_GetObjectItem(item, "seconds");
        // Images without a length hold 48 kbit/s MP3.
        track.duration_s = cJSON_IsNumber(seconds) ? seconds->valueint : track.size / 6000;
        track.trusted = true;
        ESP_LOGI(TAG, "%s - %s, %u bytes", track.title.c_str(), track.artist.c_str(),
                 static_cast<unsigned>(track.size));
        songs_.push_back(std::move(track));
    }
}

bool LocalProvider::Search(const MusicQuery& query, std::vector<MusicTrack>& tracks) {
    // The owner chose these recordings, so the title decides. People name one artist in many ways
    // (Jack, J97, K-ICM); the reply states the artist that is really playing.
    const MusicQuery wanted = query.song.empty() ? query : MusicQuery{query.song, ""};
    for (const auto& song : songs_) {
        const int score = music::Match(wanted, song.title, song.artist);
        if (score > 0) {
            tracks.push_back(song);
            tracks.back().score = score;
        }
    }
    std::stable_sort(tracks.begin(), tracks.end(),
                     [](const MusicTrack& a, const MusicTrack& b) { return a.score > b.score; });
    if (!query.song.empty()) {
        AppendRest(tracks);
    }
    return true;
}

void LocalProvider::FindMentioned(const std::string& speech, std::vector<MusicTrack>& tracks) {
    for (const auto& song : songs_) {
        const int position = music::FindRequest(speech, song.title);
        if (position >= 0) {
            tracks.push_back(song);
            // In the order they were named. The longer title wins: "Kẻ Say Tình 2" also holds "Kẻ
            // Say Tình".
            tracks.back().score = (1000 - position) * 256 +
                                  static_cast<int>(std::min<size_t>(song.title.size(), 255));
        }
    }
    std::stable_sort(tracks.begin(), tracks.end(),
                     [](const MusicTrack& a, const MusicTrack& b) { return a.score > b.score; });
    AppendRest(tracks);
}

// "Next" moves on through the rest of the library.
void LocalProvider::AppendRest(std::vector<MusicTrack>& tracks) const {
    if (tracks.empty()) {
        return;
    }
    for (const auto& song : songs_) {
        if (std::none_of(tracks.begin(), tracks.end(),
                         [&](const MusicTrack& track) { return track.data == song.data; })) {
            tracks.push_back(song);
        }
    }
}
