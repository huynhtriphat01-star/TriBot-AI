#ifndef MUSIC_DOWNLOAD_H
#define MUSIC_DOWNLOAD_H

#include <freertos/FreeRTOS.h>
#include <freertos/stream_buffer.h>

#include <atomic>
#include <memory>

#include "music_provider.h"

// Fetches one track into a buffer on a task of its own: a file, a song in flash, or a radio
// station. Shared by the reader and that task; the last owner frees it.
class MusicDownload {
public:
    // Fetching pauses, once enough is buffered, while `give_way` is not zero. Null without memory.
    static std::shared_ptr<MusicDownload> Start(const MusicTrack& track,
                                                const std::atomic<int>& give_way);
    ~MusicDownload();

    // Waits a moment for data. Returns 0 when there is none yet, or none left.
    size_t Read(uint8_t* data, size_t size);
    size_t available() const { return xStreamBufferBytesAvailable(buffer_); }
    // Nothing more will arrive; the buffer may still hold data.
    bool finished() const { return finished_; }
    bool failed() const { return failed_; }
    void Cancel() { cancelled_ = true; }

private:
    const std::string url_;
    const uint8_t* const data_;
    const size_t size_;
    const bool live_;
    const std::atomic<int>& give_way_;
    StreamBufferHandle_t buffer_ = nullptr;
    std::atomic<bool> cancelled_{false};
    std::atomic<bool> finished_{false};
    std::atomic<bool> failed_{false};

    MusicDownload(const MusicTrack& track, const std::atomic<int>& give_way);
    static void Task(void* arg);
    void FetchFile();
    void FetchStation();
    // Waits for room in the buffer.
    void Store(const void* data, size_t size);
};

#endif  // MUSIC_DOWNLOAD_H
