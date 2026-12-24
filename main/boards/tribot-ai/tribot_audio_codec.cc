#include "config.h"
#include "tribot_audio_codec.h"

#include <esp_timer.h>
#include <algorithm>
#include <cmath>
#include <vector>

TriBotAudioCodec::HighPass::HighPass(float cutoff_hz, float q, float sample_rate) {
    const float w = 2.0f * static_cast<float>(M_PI) * cutoff_hz / sample_rate;
    const float alpha = std::sin(w) / (2.0f * q);
    const float a0 = 1.0f + alpha;
    b0 = (1.0f + std::cos(w)) / 2.0f / a0;  // b1 = -2 * b0, b2 = b0
    a1 = -2.0f * std::cos(w) / a0;
    a2 = (1.0f - alpha) / a0;
}

float TriBotAudioCodec::HighPass::Process(float x) {
    const float y = b0 * x + z1;
    z1 = -2.0f * b0 * x - a1 * y + z2;
    z2 = b0 * x - a2 * y;
    return y;
}

int TriBotAudioCodec::Read(int16_t* dest, int samples) {
    std::vector<int32_t> raw(samples);
    size_t bytes_read = 0;
    if (i2s_channel_read(rx_handle_, raw.data(), samples * sizeof(int32_t), &bytes_read, 200) != ESP_OK) {
        return 0;
    }
    samples = bytes_read / sizeof(int32_t);
    constexpr float kGain = AUDIO_INPUT_GAIN / 65536.0f;
    for (int i = 0; i < samples; i++) {
        const float value = filters_[1].Process(filters_[0].Process(raw[i] * kGain));
        dest[i] = static_cast<int16_t>(std::clamp(value, -32767.0f, 32767.0f));
    }
    return samples;
}

int TriBotAudioCodec::Write(const int16_t* data, int samples) {
    output_meter_.Feed(data, samples, static_cast<uint32_t>(esp_timer_get_time() / 1000));
    return NoAudioCodecSimplex::Write(data, samples);
}
