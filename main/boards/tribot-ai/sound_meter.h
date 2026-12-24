#ifndef SOUND_METER_H
#define SOUND_METER_H

#include <array>
#include <atomic>
#include <cstdint>

// Watches what the speaker plays, for the mouth and for dancing. The audio task only copies
// samples; the analysis runs on the task that draws. A sample torn between the two is harmless
// here.
class SoundMeter {
public:
    static constexpr int kBands = 16;

    explicit SoundMeter(int sample_rate);

    // Both take milliseconds of the same clock.
    void Feed(const int16_t* samples, int count, uint32_t now_ms);
    void Analyze(uint32_t now_ms);

    float loudness() const { return loudness_; }  // 0..1, compared with the last seconds
    float beat() const { return beat_; }          // 1 on a beat, then fading
    int beats_per_minute() const { return bpm_; }
    const float* bands() const { return bands_; }

private:
    static constexpr int kSize = 256;

    const int rate_;  // Every second sample is kept
    std::array<std::atomic<int16_t>, kSize * 2> ring_{};
    std::atomic<uint32_t> written_{0};
    std::atomic<uint32_t> fed_ms_{0};

    float window_[kSize];
    float weights_[kBands];
    int edges_[kBands + 1];

    float loudness_ = 0, peak_ = 0, beat_ = 0, bass_average_ = 0;
    float bands_[kBands] = {};
    float band_peak_ = 0;
    uint32_t last_beat_ms_ = 0, last_ms_ = 0;
    float interval_ms_ = 0;
    int bpm_ = 0;
};

#endif  // SOUND_METER_H
