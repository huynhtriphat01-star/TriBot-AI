#ifndef ECHO_REFERENCE_H
#define ECHO_REFERENCE_H

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

// Tells what the speaker played while the microphone recorded a given sample, so that the echo of the
// speaker can be removed. Both run from one clock but start at different moments, so each block of the
// microphone is tied to a place in the played signal once, by the time at which both were finished.
//
// The first three functions are called from the I2S interrupts of one core, the others from one task.
class EchoReference {
public:
    static constexpr int kMicRate = 16000, kPlayRate = 24000;

    // `mic_block` is the number of samples in one DMA block of the microphone.
    explicit EchoReference(int mic_block);

    void OnPlayed(const int32_t* samples, int count, int64_t now_us);
    void OnMicBlock(int64_t now_us);
    void OnMicBlockLost() { lost_.fetch_add(1, std::memory_order_release); }

    // The microphone starts again. It must be stopped during the call.
    void RestartMic();
    // Blocks that the microphone lost because nobody read them in time
    uint32_t lost() const { return lost_; }
    // Whether the speaker has already played what Read() needs for the next `count` samples.
    bool Ready(int count) const;
    // The reference for the next `count` samples of the microphone, at its rate. Zeros while nothing plays.
    void Read(int16_t* out, int count);

private:
    static constexpr int kRing = 8192;        // 340 ms
    static constexpr int kBlocks = 16;
    static constexpr int kTaps = 24;
    static constexpr int kRun = 80;           // Samples per step, to keep the stack small
    static constexpr int64_t kSilent = -1;
    // The reference runs a little ahead, because an echo canceller only looks back.
    static constexpr int kLead = kPlayRate / 500;

    const int mic_block_;
    std::vector<int16_t> played_;             // Ring
    std::atomic<uint32_t> play_count_{0};
    int64_t played_at_us_ = 0;
    std::array<std::atomic<int64_t>, kBlocks> ends_;  // Where in the played signal each block ends
    std::atomic<uint32_t> blocks_{0}, lost_{0};
    int64_t last_end_ = kSilent;
    uint64_t read_ = 0;
    std::array<std::array<float, kTaps>, 2> filter_;  // For whole and for half positions

    int64_t EndOf(uint64_t sample) const;
};

#endif  // ECHO_REFERENCE_H
