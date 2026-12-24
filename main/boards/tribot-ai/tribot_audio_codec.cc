#include "tribot_audio_codec.h"
#include "config.h"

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

TriBotAudioCodec::TriBotAudioCodec(int input_sample_rate, int output_sample_rate,
                                   gpio_num_t spk_bclk, gpio_num_t spk_ws, gpio_num_t spk_dout,
                                   gpio_num_t mic_sck, gpio_num_t mic_ws, gpio_num_t mic_din)
    : NoAudioCodecSimplex(input_sample_rate, output_sample_rate, spk_bclk, spk_ws, spk_dout,
                          mic_sck, mic_ws, mic_din) {
    static_assert(AUDIO_INPUT_SAMPLE_RATE == EchoReference::kMicRate &&
                  AUDIO_OUTPUT_SAMPLE_RATE == EchoReference::kPlayRate);
    input_reference_ = true;
    input_channels_ = 2;

    i2s_event_callbacks_t played = {};
    played.on_sent = [](i2s_chan_handle_t, i2s_event_data_t* event, void* self) {
        // The driver clears the buffer only after this call.
        static_cast<TriBotAudioCodec*>(self)->reference_.OnPlayed(
            static_cast<const int32_t*>(event->dma_buf), event->size / sizeof(int32_t),
            esp_timer_get_time());
        return false;
    };
    ESP_ERROR_CHECK(i2s_channel_register_event_callback(tx_handle_, &played, this));
    i2s_event_callbacks_t recorded = {};
    recorded.on_recv = [](i2s_chan_handle_t, i2s_event_data_t*, void* self) {
        static_cast<TriBotAudioCodec*>(self)->reference_.OnMicBlock(esp_timer_get_time());
        return false;
    };
    recorded.on_recv_q_ovf = [](i2s_chan_handle_t, i2s_event_data_t*, void* self) {
        static_cast<TriBotAudioCodec*>(self)->reference_.OnMicBlockLost();
        return false;
    };
    ESP_ERROR_CHECK(i2s_channel_register_event_callback(rx_handle_, &recorded, this));
}

void TriBotAudioCodec::EnableInput(bool enable) {
    if (enable && !input_enabled_) {
        reference_.RestartMic();
    }
    NoAudioCodecSimplex::EnableInput(enable);
}

// `samples` counts both channels.
int TriBotAudioCodec::Read(int16_t* dest, int samples) {
    int frames = samples / 2;
    raw_.resize(frames);
    size_t bytes_read = 0;
    if (i2s_channel_read(rx_handle_, raw_.data(), frames * sizeof(int32_t), &bytes_read, 200) !=
        ESP_OK) {
        return 0;
    }
    frames = bytes_read / sizeof(int32_t);
    // The speaker finishes its block up to 10 ms after the microphone.
    for (int i = 0; i < 3 && !reference_.Ready(frames); i++) {
        vTaskDelay(1);
    }
    played_.resize(frames);
    reference_.Read(played_.data(), frames);
    // Pauses within a song keep the lower gain, because each change upsets the echo canceller.
    constexpr int kHold = AUDIO_INPUT_SAMPLE_RATE / 2;
    for (int i = 0; i < frames; i++) {
        quiet_ = std::abs(played_[i]) > 20 ? 0 : std::min(quiet_ + 1, kHold);
        const float wanted = quiet_ < kHold ? AUDIO_INPUT_GAIN_PLAYING : AUDIO_INPUT_GAIN;
        gain_ += (wanted - gain_) * 0.004f;  // Within some 15 ms
        const float value = gain_ * filters_[1].Process(filters_[0].Process(raw_[i] / 65536.0f));
        dest[2 * i] = static_cast<int16_t>(std::clamp(value, -32767.0f, 32767.0f));
        dest[2 * i + 1] = played_[i];
    }
    return frames * 2;
}

int TriBotAudioCodec::Write(const int16_t* data, int samples) {
    output_meter_.Feed(data, samples, static_cast<uint32_t>(esp_timer_get_time() / 1000));
    return NoAudioCodecSimplex::Write(data, samples);
}
