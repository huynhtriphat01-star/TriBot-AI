#ifndef TRIBOT_AUDIO_CODEC_H
#define TRIBOT_AUDIO_CODEC_H

#include "codecs/no_audio_codec.h"
#include "sound_meter.h"

// Removes hum and slow drift from the INMP441 before the signal is amplified. The stock driver
// amplifies first, so on this board the noise alone could clip and hide the wake word.
class TriBotAudioCodec : public NoAudioCodecSimplex {
public:
    using NoAudioCodecSimplex::NoAudioCodecSimplex;

    SoundMeter& output_meter() { return output_meter_; }

private:
    struct HighPass {
        float b0, a1, a2;
        float z1 = 0, z2 = 0;
        HighPass(float cutoff_hz, float q, float sample_rate);
        float Process(float x);
    };

    // Two sections make a 4th order Butterworth filter.
    HighPass filters_[2] = {{AUDIO_INPUT_HIGH_PASS_HZ, 0.5412f, AUDIO_INPUT_SAMPLE_RATE},
                            {AUDIO_INPUT_HIGH_PASS_HZ, 1.3066f, AUDIO_INPUT_SAMPLE_RATE}};

    SoundMeter output_meter_{AUDIO_OUTPUT_SAMPLE_RATE};

    int Read(int16_t* dest, int samples) override;
    int Write(const int16_t* data, int samples) override;
};

#endif  // TRIBOT_AUDIO_CODEC_H
