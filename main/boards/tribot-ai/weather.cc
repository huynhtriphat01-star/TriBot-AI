#include "weather.h"

#include <cJSON.h>

#include "cjson_utils.h"
#include "music/music_http.h"
#include "settings.h"

namespace {
const char* Describe(int code) {
    if (code == 0)
        return "trời quang";
    if (code <= 2)
        return "có mây rải rác";
    if (code == 3)
        return "nhiều mây";
    if (code <= 48)
        return "sương mù";
    if (code <= 57)
        return "mưa phùn";
    if (code <= 67)
        return "có mưa";
    if (code <= 77)
        return "có tuyết";
    if (code <= 82)
        return "mưa rào";
    if (code <= 86)
        return "mưa tuyết";
    return "có dông";
}

CJsonUniquePtr Fetch(const std::string& url) {
    auto http = music::OpenUrl(url);
    if (!http) {
        return nullptr;
    }
    const std::string body = http->ReadAll();
    http->Close();
    return CJsonUniquePtr(cJSON_ParseWithLength(body.data(), body.size()));
}

std::string Status(const char* status) { return std::string("{\"status\":\"") + status + "\"}"; }

double Number(const cJSON* object, const char* key, int index = -1) {
    const cJSON* item = cJSON_GetObjectItem(object, key);
    if (index >= 0) {
        item = cJSON_GetArrayItem(item, index);
    }
    return cJSON_IsNumber(item) ? item->valuedouble : 0;
}
}  // namespace

std::string GetWeather(const std::string& city) {
    std::string name, place;
    if (city.empty()) {
        Settings settings("companion", false);
        name = settings.GetString("city");
        place = settings.GetString("place");
        if (place.empty()) {
            return Status("ask_user_for_city");
        }
    } else {
        auto found =
            Fetch("https://geocoding-api.open-meteo.com/v1/search?count=1&language=vi&name=" +
                  music::UrlEncode(city));
        if (!found) {
            return Status("unreachable");
        }
        const cJSON* first = cJSON_GetArrayItem(cJSON_GetObjectItem(found.get(), "results"), 0);
        const cJSON* title = cJSON_GetObjectItem(first, "name");
        if (!cJSON_IsString(title)) {
            return Status("city_not_found");
        }
        name = title->valuestring;
        place = "latitude=" + std::to_string(Number(first, "latitude")) +
                "&longitude=" + std::to_string(Number(first, "longitude"));
    }

    auto forecast = Fetch(
        "https://api.open-meteo.com/v1/forecast?" + place +
        "&current=temperature_2m,relative_humidity_2m,weather_code"
        "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
        "&timezone=auto&forecast_days=2");
    const cJSON* now = cJSON_GetObjectItem(forecast.get(), "current");
    const cJSON* daily = cJSON_GetObjectItem(forecast.get(), "daily");
    if (!cJSON_IsObject(now) || !cJSON_IsObject(daily)) {
        return Status("unreachable");
    }
    if (!city.empty()) {
        Settings settings("companion", true);
        settings.SetString("city", name);
        settings.SetString("place", place);
    }

    CJsonUniquePtr root(cJSON_CreateObject());
    cJSON_AddStringToObject(root.get(), "city", name.c_str());
    cJSON* current = cJSON_AddObjectToObject(root.get(), "now");
    cJSON_AddNumberToObject(current, "celsius",
                            static_cast<int>(Number(now, "temperature_2m") + 0.5));
    cJSON_AddNumberToObject(current, "humidity_percent", Number(now, "relative_humidity_2m"));
    cJSON_AddStringToObject(current, "sky",
                            Describe(static_cast<int>(Number(now, "weather_code"))));
    for (int day = 0; day < 2; day++) {
        cJSON* item = cJSON_AddObjectToObject(root.get(), day == 0 ? "today" : "tomorrow");
        cJSON_AddNumberToObject(item, "max",
                                static_cast<int>(Number(daily, "temperature_2m_max", day) + 0.5));
        cJSON_AddNumberToObject(item, "min",
                                static_cast<int>(Number(daily, "temperature_2m_min", day) + 0.5));
        cJSON_AddNumberToObject(item, "rain_chance_percent",
                                Number(daily, "precipitation_probability_max", day));
        cJSON_AddStringToObject(item, "sky",
                                Describe(static_cast<int>(Number(daily, "weather_code", day))));
    }
    CJsonStringUniquePtr text(cJSON_PrintUnformatted(root.get()));
    return text ? text.get() : Status("error");
}
