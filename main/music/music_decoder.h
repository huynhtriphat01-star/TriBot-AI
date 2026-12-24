#ifndef MUSIC_DECODER_H
#define MUSIC_DECODER_H

#include <esp_audio_simple_dec.h>

#include <cstdint>
#include <vector>

#include "music_provider.h"

// Turns MP3, Ogg Opus or AAC into mono samples at the rate of the speaker.
class MusicDecoder {
public:
    // Call once, before the first decoder.
    static void RegisterFormats();

    MusicDecoder(const MusicTrack& track, uint32_t output_rate);
    ~MusicDecoder();
    MusicDecoder(const MusicDecoder&) = delete;
    MusicDecoder& operator=(const MusicDecoder&) = delete;

    // `data` must stay valid until Next() returns false.
    void Feed(uint8_t* data, size_t size);
    // Decodes one frame and appends its samples. Returns false when it needs more data or failed.
    bool Next(std::vector<int16_t>& pcm);
    bool failed() const { return failed_; }

private:
    const uint32_t output_rate_;
    esp_audio_simple_dec_handle_t decoder_ = nullptr;
    void* resampler_ = nullptr;  // esp_ae_rate_cvt_handle_t
    uint32_t input_rate_ = 0;
    esp_audio_simple_dec_raw_t raw_ = {};
    std::vector<uint8_t> decoded_;
    std::vector<int16_t> mono_;
    bool failed_ = false;

    void SetInputRate(uint32_t rate);
};

#endif  // MUSIC_DECODER_H
