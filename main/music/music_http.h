#ifndef MUSIC_HTTP_H
#define MUSIC_HTTP_H

#include <memory>
#include <string>

#include "http.h"

namespace music {

// Opens a GET request, following redirects. Returns nullptr unless the final status is 2xx.
std::unique_ptr<Http> OpenUrl(std::string url, size_t offset = 0, int timeout_ms = 8000);
// Hands back a connection whose reply was read to the end. The next request to the same host then
// skips the TLS handshake, which takes the chip one to three seconds.
void Recycle(std::unique_ptr<Http> http, const std::string& url);
std::string UrlEncode(const std::string& text);

}  // namespace music

#endif  // MUSIC_HTTP_H
