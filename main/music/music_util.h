#ifndef MUSIC_UTIL_H
#define MUSIC_UTIL_H

#include <esp_timer.h>
#include <cJSON.h>

#include <initializer_list>
#include <string>
#include <utility>

#include "cjson_utils.h"

namespace music {

inline uint32_t NowMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

// The answer of a tool: a JSON object of strings.
template <typename Fields = std::initializer_list<std::pair<const char*, std::string>>>
std::string Json(const Fields& fields) {
    CJsonUniquePtr root(cJSON_CreateObject());
    for (const auto& [key, value] : fields) {
        cJSON_AddStringToObject(root.get(), key, value.c_str());
    }
    CJsonStringUniquePtr text(cJSON_PrintUnformatted(root.get()));
    return text ? text.get() : "{}";
}

}  // namespace music

#endif  // MUSIC_UTIL_H
