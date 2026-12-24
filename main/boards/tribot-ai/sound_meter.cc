#include "sound_meter.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr float kPi = 3.14159265f;
constexpr int32_t kSilentAfterMs = 250;

// In place, size a power of two.
void Fft(float* re, float* im, int n) {
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (int length = 2; length <= n; length <<= 1) {
        const float step = -2 * kPi / length;
        const float sr = std::cos(step), si = std::sin(step);
        for (int start = 0; start < n; start += length) {
            float wr = 1, wi = 0;
            for (int k = start; k < start + length / 2; k++) {
                const int m = k + length / 2;
                const float tr = re[m] * wr - im[m] * wi, ti = re[m] * wi + im[m] * wr;
                re[m] = re[k] - tr;
                im[m] = im[k] - ti;
                re[k] += tr;
                im[k] += ti;
                const float next = wr * sr - wi * si;
                wi = wr * si + wi * sr;
                wr = next;
            }
        }
    }
}
}  // namespace

SoundMeter::SoundMeter(int sample_rate) : rate_(sample_rate / 2) {
    for (int i = 0; i < kSize; i++) {
        window_[i] = 0.5f - 0.5f * std::cos(2 * kPi * i / kSize);
    }
    // Bands from 60 Hz to 5 kHz, each a third wider than the one before.
    for (int b = 0; b <= kBands; b++) {
        const float frequency = 60 * std::pow(83.0f, static_cast<float>(b) / kBands);
        edges_[b] = std::clamp(static_cast<int>(frequency * kSize / rate_ + 0.5f), 1, kSize / 2);
    }
    for (int b = 0; b < kBands; b++) {
        weights_[b] = 0.6f + 0.1f * b;  // Music is weaker towards the top
    }
}

void SoundMeter::Feed(const int16_t* samples, int count, uint32_t now_ms) {
    uint32_t at = written_.load(std::memory_order_relaxed);
    for (int i = 0; i + 1 < count; i += 2) {
        ring_[at++ % ring_.size()].store((samples[i] + samples[i + 1]) / 2,
                                         std::memory_order_relaxed);
    }
    written_.store(at, std::memory_order_release);
    fed_ms_.store(now_ms, std::memory_order_relaxed);
}

void SoundMeter::Analyze(uint32_t now_ms) {
    const float seconds = std::min<uint32_t>(now_ms - last_ms_, 200) / 1000.0f;
    last_ms_ = now_ms;
    beat_ = std::max(0.0f, beat_ - seconds * 5);
    if (static_cast<int32_t>(now_ms - fed_ms_.load(std::memory_order_relaxed)) > kSilentAfterMs) {
        loudness_ = 0;
        peak_ = band_peak_ = bass_average_ = 0;
        bpm_ = 0;
        interval_ms_ = 0;
        std::fill(std::begin(bands_), std::end(bands_), 0.0f);
        return;
    }

    static float re[kSize], im[kSize];  // Only the drawing task comes here
    const uint32_t end = written_.load(std::memory_order_acquire);
    float power = 0;
    for (int i = 0; i < kSize; i++) {
        const float value =
            ring_[(end - kSize + i) % ring_.size()].load(std::memory_order_relaxed) / 32768.0f;
        power += value * value;
        re[i] = value * window_[i];
        im[i] = 0;
    }
    const float level = std::sqrt(power / kSize);
    peak_ = std::max({level, peak_ * (1 - 0.3f * seconds), 0.01f});
    loudness_ = level / peak_;

    Fft(re, im, kSize);
    float now[kBands], highest = 1e-4f;
    for (int b = 0; b < kBands; b++) {
        const int first = edges_[b], last = std::max(edges_[b + 1], first + 1);
        float sum = 0;
        for (int k = first; k < last; k++) {
            sum = std::max(sum, re[k] * re[k] + im[k] * im[k]);
        }
        now[b] = std::sqrt(sum) * weights_[b];
        highest = std::max(highest, now[b]);
    }
    band_peak_ = std::max(highest, band_peak_ * (1 - 0.4f * seconds));
    for (int b = 0; b < kBands; b++) {
        bands_[b] = std::max(std::sqrt(now[b] / band_peak_), bands_[b] - seconds * 3);
    }

    const float bass = now[0] + now[1] + now[2];
    const uint32_t since = now_ms - last_beat_ms_;
    if (bass > bass_average_ * 1.4f && bass > 0.02f && since > 250) {
        beat_ = 1;
        if (since < 1500) {
            interval_ms_ = interval_ms_ == 0 ? since : interval_ms_ * 0.8f + since * 0.2f;
            bpm_ = static_cast<int>(60000 / interval_ms_);
        }
        last_beat_ms_ = now_ms;
    } else if (since > 4000) {
        bpm_ = 0;
        interval_ms_ = 0;
    }
    const float follow = std::min(1.0f, seconds * 3);
    bass_average_ += (bass - bass_average_) * follow;
}
