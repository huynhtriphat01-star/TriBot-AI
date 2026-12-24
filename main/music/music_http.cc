#include "music_http.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <cctype>
#include <mutex>

#include "board.h"

#define TAG "MusicHttp"

namespace music {
namespace {
constexpr int64_t kIdleLimitUs = 60 * 1000000LL;  // Servers rarely wait longer

// One connection is worth its memory; more are not.
std::mutex idle_mutex;
std::unique_ptr<Http> idle_http;
std::string idle_host;
int64_t idle_since = 0;

std::string HostOf(const std::string& url) {
    const size_t start = url.find("://");
    return start == std::string::npos ? "" : url.substr(0, url.find('/', start + 3));
}

std::unique_ptr<Http> TakeIdle(const std::string& url) {
    std::lock_guard<std::mutex> lock(idle_mutex);
    if (!idle_http || idle_host != HostOf(url) ||
        esp_timer_get_time() - idle_since > kIdleLimitUs) {
        return nullptr;
    }
    return std::move(idle_http);
}
}  // namespace

void Recycle(std::unique_ptr<Http> http, const std::string& url) {
    std::unique_ptr<Http> old;  // Closed after the lock is released
    std::lock_guard<std::mutex> lock(idle_mutex);
    old = std::move(idle_http);
    idle_http = std::move(http);
    idle_host = HostOf(url);
    idle_since = esp_timer_get_time();
}

std::unique_ptr<Http> OpenUrl(std::string url, size_t offset, int timeout_ms) {
    for (int hop = 0; hop < 6; hop++) {
        auto http = TakeIdle(url);
        const bool reused = http != nullptr;
        if (!http) {
            http = Board::GetInstance().GetNetwork()->CreateHttp(3);
        }
        if (!http) {
            return nullptr;
        }
        http->SetKeepAlive(true);
        http->SetTimeout(timeout_ms);
        http->SetHeader("User-Agent", "esp32-voice-assistant/1.0");
        http->SetHeader("Accept-Encoding", "identity");
        if (offset > 0) {
            http->SetHeader("Range", "bytes=" + std::to_string(offset) + "-");
        }
        if (!http->Open("GET", url)) {
            if (reused) {
                continue;  // The server had closed it; connect afresh
            }
            ESP_LOGW(TAG, "Connection failed");
            return nullptr;
        }
        auto status = http->GetStatusCode();
        if (!status) {
            if (reused) {
                continue;
            }
            ESP_LOGW(TAG, "No response");
            return nullptr;
        }
        if (*status == (offset > 0 ? 206 : 200)) {
            return http;
        }
        if (*status < 300 || *status >= 400) {
            ESP_LOGW(TAG, "HTTP status %d", *status);
            return nullptr;
        }
        const std::string location = http->GetResponseHeader("location");
        Recycle(std::move(http), url);
        if (location.empty()) {
            return nullptr;
        }
        if (location[0] == '/') {
            const size_t host_end = url.find('/', url.find("://") + 3);
            url = url.substr(0, host_end) + location;
        } else {
            url = location;
        }
    }
    ESP_LOGW(TAG, "Too many redirects");
    return nullptr;
}

std::string UrlEncode(const std::string& text) {
    static const char kHex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += kHex[c >> 4];
            out += kHex[c & 15];
        }
    }
    return out;
}

}  // namespace music
