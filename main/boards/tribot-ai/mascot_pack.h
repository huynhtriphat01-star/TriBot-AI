#ifndef MASCOT_PACK_H
#define MASCOT_PACK_H

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

// Reads the file made by scripts/pack_mascot.py. The bytes stay where they are, usually in flash,
// and must outlive the pack. They are checked once, in Load(): a pack may come from anybody.
class MascotPack {
public:
    enum class Role : uint8_t {
        kBody,
        kEyes,
        kMouth,
        kArmLeft,
        kArmRight,
        kProp,
        kShadow,
        kFrames
    };
    static constexpr uint16_t kNone = 0xFFFF;

    struct Sprite {
        uint32_t offset, size;
        uint16_t width, height;
        int16_t pivot_x, pivot_y;
    };
    struct Layer {
        uint16_t sprite;  // kFrames: the first frame
        uint16_t second;  // Eyes: closed. Mouth: half open. kFrames: number of frames
        uint16_t third;   // Mouth: open. kFrames: milliseconds per frame
        int16_t x, y;     // Where the pivot goes, from the point the mascot stands on
        int16_t angle;    // Arms: degrees from hanging down
        Role role;
        uint8_t reserved;
    };
    struct Expression {
        char name[16];
        uint16_t first, count;
    };

    bool Load(const uint8_t* data, size_t size);
    bool loaded() const { return data_ != nullptr; }
    size_t sprite_count() const { return sprites_.size(); }
    size_t expression_count() const { return expressions_.size(); }
    const Sprite& sprite(size_t index) const { return sprites_[index]; }
    const Layer* layers(const Expression& e) const { return layers_.data() + e.first; }
    // The expression, or the closest one that the pack has. Null only without a pack.
    const Expression* Find(std::string_view name) const;
    // Pixels as 0xAABBGGRR with the colours already multiplied by alpha.
    // Fills width * height pixels.
    void Decode(size_t index, uint32_t* pixels) const;

private:
    const uint8_t* data_ = nullptr;
    std::vector<Sprite> sprites_;
    std::vector<Expression> expressions_;
    std::vector<Layer> layers_;

    const Expression* Exact(std::string_view name) const;
};

#endif  // MASCOT_PACK_H
