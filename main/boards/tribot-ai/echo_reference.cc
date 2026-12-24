// Runs 16,000 times a second, so its speed matters more than its size.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif

#include "echo_reference.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {
constexpr int64_t kStoppedAfterUs = 25000;  // The speaker finishes a block every 10 ms
constexpr int kJitter = EchoReference::kPlayRate / 500;
constexpr float kPi = 3.14159265f;
}  // namespace

EchoReference::EchoReference(int mic_block) : mic_block_(mic_block), played_(kRing) {
    for (auto& end : ends_) {
        end = kSilent;
    }
    // Low-pass at 7 kHz, half a sample apart: the rates are 3 to 2.
    for (int phase = 0; phase < 2; phase++) {
        float sum = 0;
        for (int i = 0; i < kTaps; i++) {
            const float x = i - (kTaps / 2 - 1) - phase * 0.5f;
            const float angle = 2 * kPi * 7000 / kPlayRate * x;
            const float window = 0.5f + 0.5f * std::cos(2 * kPi * x / (kTaps + 1));
            filter_[phase][i] = (x == 0 ? 1.0f : std::sin(angle) / angle) * window;
            sum += filter_[phase][i];
        }
        for (float& value : filter_[phase]) {
            value /= sum;
        }
    }
}

void EchoReference::OnPlayed(const int32_t* samples, int count, int64_t now_us) {
    uint32_t at = play_count_.load(std::memory_order_relaxed);
    for (int i = 0; i < count; i++) {
        played_[at++ % kRing] = static_cast<int16_t>(samples[i] >> 16);
    }
    played_at_us_ = now_us;
    play_count_.store(at, std::memory_order_release);
}

void EchoReference::OnMicBlock(int64_t now_us) {
    int64_t end = kSilent;
    const int64_t since = now_us - played_at_us_;
    if (played_at_us_ != 0 && since < kStoppedAfterUs) {
        const uint32_t count = play_count_.load(std::memory_order_relaxed);
        end = static_cast<int64_t>(count) + since * kPlayRate / 1000000;
        // One clock: the distance between blocks is exact, and only the measured time wavers.
        const int64_t expected = last_end_ + mic_block_ * kPlayRate / kMicRate;
        if (last_end_ != kSilent && std::llabs(end - expected) <= kJitter) {
            end = expected;
        }
    }
    last_end_ = end;
    const uint32_t block = blocks_.load(std::memory_order_relaxed);
    ends_[block % kBlocks].store(end, std::memory_order_relaxed);
    blocks_.store(block + 1, std::memory_order_release);
}

void EchoReference::RestartMic() {
    blocks_ = 0;
    lost_ = 0;
    last_end_ = kSilent;
    read_ = 0;
}

int64_t EchoReference::EndOf(uint64_t sample) const {
    const uint32_t block =
        static_cast<uint32_t>(sample / mic_block_) + lost_.load(std::memory_order_acquire);
    const uint32_t blocks = blocks_.load(std::memory_order_acquire);
    if (block >= blocks || blocks - block > kBlocks) {
        return kSilent;
    }
    return ends_[block % kBlocks].load(std::memory_order_relaxed);
}

bool EchoReference::Ready(int count) const {
    const uint64_t last = read_ + count - 1;
    const int64_t end = EndOf(last);
    if (end == kSilent) {
        return true;
    }
    const int64_t position =
        end - (mic_block_ - static_cast<int>(last % mic_block_)) * 3 / 2 + kLead + kTaps / 2 + 3;
    return static_cast<int64_t>(play_count_.load(std::memory_order_acquire)) >= position;
}

void EchoReference::Read(int16_t* out, int count) {
    std::fill_n(out, count, 0);
    while (count > 0) {
        // Everything up to the end of a microphone block lies in one stretch of the played signal.
        const int in_block = static_cast<int>(read_ % mic_block_);
        const int run = std::min({count, mic_block_ - in_block, kRun});
        const int64_t end = EndOf(read_);
        const int64_t twice = (end + kLead) * 2 - (mic_block_ - in_block) * 3;
        const int64_t first = (twice >> 1) - (kTaps / 2 - 1);
        const int needed = run * 3 / 2 + kTaps + 1;
        const int64_t played = play_count_.load(std::memory_order_acquire);
        if (end != kSilent && first >= 0 && first + needed <= played &&
            played - first < kRing - 512) {
            float window[kRun * 3 / 2 + kTaps + 1];
            for (int i = 0; i < needed; i++) {
                window[i] = played_[static_cast<uint32_t>(first + i) % kRing];
            }
            const int half = static_cast<int>(twice & 1);
            for (int i = 0; i < run; i++) {
                const int position = i * 3 + half;
                const float* at = window + position / 2;
                const float* filter = filter_[position & 1].data();
                float sum = 0;
                for (int tap = 0; tap < kTaps; tap++) {
                    sum += filter[tap] * at[tap];
                }
                out[i] = static_cast<int16_t>(std::clamp(sum, -32767.0f, 32767.0f));
            }
        }
        out += run;
        count -= run;
        read_ += run;
    }
}
