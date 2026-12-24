#include "music_decoder.h"

#include <esp_aac_dec.h>
#include <esp_ae_rate_cvt.h>
#include <esp_audio_simple_dec_default.h>
#include <esp_log.h>
#include <esp_mp3_dec.h>
#include <esp_opus_dec.h>

#include <cstring>

#define TAG "MusicDecoder"

void MusicDecoder::RegisterFormats() {
    esp_mp3_dec_register();
    esp_aac_dec_register();
    esp_opus_dec_register();
    esp_audio_simple_dec_register_default();
}

MusicDecoder::MusicDecoder(const MusicTrack& track, uint32_t output_rate)
    : output_rate_(output_rate), decoded_(8192) {
    esp_audio_simple_dec_cfg_t config = {};
    // Stored songs may be Opus, which sounds acceptable at a third of the MP3 bit rate.
    const bool opus = track.data != nullptr && track.size > 4 && memcmp(track.data, "OggS", 4) == 0;
    config.dec_type = track.live ? ESP_AUDIO_SIMPLE_DEC_TYPE_AAC
                      : opus     ? ESP_AUDIO_SIMPLE_DEC_TYPE_OGG
                                 : ESP_AUDIO_SIMPLE_DEC_TYPE_MP3;
    esp_audio_simple_dec_open(&config, &decoder_);
    failed_ = decoder_ == nullptr;
}

MusicDecoder::~MusicDecoder() {
    if (resampler_ != nullptr) {
        esp_ae_rate_cvt_close(resampler_);
    }
    if (decoder_ != nullptr) {
        esp_audio_simple_dec_close(decoder_);
    }
}

void MusicDecoder::Feed(uint8_t* data, size_t size) {
    raw_ = {};
    raw_.buffer = data;
    raw_.len = size;
}

bool MusicDecoder::Next(std::vector<int16_t>& pcm) {
    while (!failed_ && raw_.len > 0) {
        esp_audio_simple_dec_out_t frame = {};
        frame.buffer = decoded_.data();
        frame.len = decoded_.size();
        raw_.consumed = 0;
        const auto result = esp_audio_simple_dec_process(decoder_, &raw_, &frame);
        if (result == ESP_AUDIO_ERR_BUFF_NOT_ENOUGH) {
            decoded_.resize(frame.needed_size);
            continue;
        }
        if (result != ESP_AUDIO_ERR_OK) {
            ESP_LOGE(TAG, "Decode error %d", static_cast<int>(result));
            failed_ = true;
            break;
        }
        raw_.buffer += raw_.consumed;
        raw_.len -= raw_.consumed;
        if (frame.decoded_size == 0) {
            if (raw_.consumed == 0) {
                break;
            }
            continue;
        }

        esp_audio_simple_dec_info_t info = {};
        esp_audio_simple_dec_get_info(decoder_, &info);
        if (info.channel == 0 || info.sample_rate == 0 || info.bits_per_sample != 16) {
            continue;
        }
        if (input_rate_ != info.sample_rate) {
            SetInputRate(info.sample_rate);
            ESP_LOGI(TAG, "%lu Hz, %u ch, %lu bit/s", info.sample_rate, info.channel, info.bitrate);
        }
        const auto* samples = reinterpret_cast<const int16_t*>(decoded_.data());
        const size_t channels = info.channel;
        const size_t frames = frame.decoded_size / sizeof(int16_t) / channels;
        mono_.resize(frames);
        for (size_t i = 0; i < frames; i++) {
            mono_[i] = channels == 1 ? samples[i]
                                     : (samples[channels * i] + samples[channels * i + 1]) / 2;
        }
        if (resampler_ == nullptr) {
            pcm.insert(pcm.end(), mono_.begin(), mono_.end());
            return true;
        }
        uint32_t count = 0;
        esp_ae_rate_cvt_get_max_out_sample_num(resampler_, frames, &count);
        const size_t old_size = pcm.size();
        pcm.resize(old_size + count);
        esp_ae_rate_cvt_process(resampler_, mono_.data(), frames, pcm.data() + old_size, &count);
        pcm.resize(old_size + count);
        return true;
    }
    return false;
}

void MusicDecoder::SetInputRate(uint32_t rate) {
    if (resampler_ != nullptr) {
        esp_ae_rate_cvt_close(resampler_);
        resampler_ = nullptr;
    }
    input_rate_ = rate;
    if (rate == output_rate_) {
        return;
    }
    esp_ae_rate_cvt_cfg_t config = {};
    config.src_rate = rate;
    config.dest_rate = output_rate_;
    config.channel = 1;
    config.bits_per_sample = 16;
    config.complexity = 2;
    config.perf_type = ESP_AE_RATE_CVT_PERF_TYPE_SPEED;
    esp_ae_rate_cvt_open(&config, &resampler_);
}
