#include "mascot_pack.h"

#include <algorithm>
#include <cstring>

namespace {
constexpr char kMagic[] = "TRIMASC1";
constexpr size_t kHeaderSize = 16;
constexpr size_t kPaletteSize = 64;
constexpr int kMaxSide = 160;
constexpr size_t kMaxItems = 1024;

static_assert(sizeof(MascotPack::Sprite) == 16 && sizeof(MascotPack::Expression) == 20 &&
              sizeof(MascotPack::Layer) == 14);

// What to show when a pack lacks an expression. Never leads from a gentle one to a joking one.
struct Fallback {
    const char* name;
    const char* instead;
};
constexpr Fallback kFallbacks[] = {
    {"laugh", "happy"},    {"cry", "sad"},     {"shy", "happy"},      {"shocked", "surprised"},
    {"idea", "happy"},     {"wink", "happy"},  {"cool", "proud"},     {"proud", "happy"},
    {"yummy", "happy"},    {"kiss", "love"},   {"love", "happy"},     {"sleep", "sleepy"},
    {"sleepy", "relaxed"}, {"silly", "laugh"}, {"confused", "think"}, {"listen", "neutral"},
    {"care", "relaxed"},   {"cheer", "happy"}, {"encourage", "care"}, {"greet", "happy"},
    {"sing", "happy"},     {"groove", "sing"}, {"peek", "neutral"},   {"blanket", "sleepy"},
    {"hush", "wink"},      {"rage", "angry"},  {"vibe", "relaxed"},   {"worry", "sad"},
    {"dizzy", "confused"},
};

template <typename T>
bool ReadTable(const uint8_t* data, size_t size, size_t& at, size_t count, std::vector<T>& out) {
    if (count == 0 || count > kMaxItems || size - at < count * sizeof(T)) {
        return false;
    }
    out.resize(count);
    memcpy(out.data(), data + at, count * sizeof(T));
    at += count * sizeof(T);
    return true;
}
}  // namespace

bool MascotPack::Load(const uint8_t* data, size_t size) {
    data_ = nullptr;
    if (data == nullptr || size < kHeaderSize || memcmp(data, kMagic, 8) != 0) {
        return false;
    }
    uint16_t counts[3];
    memcpy(counts, data + 8, sizeof(counts));
    size_t at = kHeaderSize;
    if (!ReadTable(data, size, at, counts[0], sprites_) ||
        !ReadTable(data, size, at, counts[1], expressions_) ||
        !ReadTable(data, size, at, counts[2], layers_)) {
        return false;
    }
    for (const auto& s : sprites_) {
        if (s.width == 0 || s.height == 0 || s.width > kMaxSide || s.height > kMaxSide ||
            s.size < kPaletteSize || s.offset > size || s.size > size - s.offset) {
            return false;
        }
    }
    for (const auto& layer : layers_) {
        if (layer.role == Role::kFrames) {
            if (layer.second == 0 || layer.third == 0 ||
                layer.sprite + layer.second > sprites_.size()) {
                return false;
            }
            continue;
        }
        const auto valid = [&](uint16_t index) {
            return index == kNone || index < sprites_.size();
        };
        if (layer.sprite >= sprites_.size() || !valid(layer.second) || !valid(layer.third) ||
            layer.role > Role::kFrames) {
            return false;
        }
    }
    for (auto& e : expressions_) {
        e.name[sizeof(e.name) - 1] = '\0';
        if (e.count == 0 || e.first + e.count > layers_.size()) {
            return false;
        }
    }
    if (Exact("neutral") == nullptr) {
        return false;
    }
    data_ = data;
    return true;
}

const MascotPack::Expression* MascotPack::Exact(std::string_view name) const {
    for (const auto& e : expressions_) {
        if (name == e.name) {
            return &e;
        }
    }
    return nullptr;
}

const MascotPack::Expression* MascotPack::Find(std::string_view name) const {
    if (!loaded()) {
        return nullptr;
    }
    for (int step = 0; step < 6; step++) {
        if (const auto* e = Exact(name)) {
            return e;
        }
        const auto* next = std::find_if(std::begin(kFallbacks), std::end(kFallbacks),
                                        [&](const Fallback& f) { return name == f.name; });
        if (next == std::end(kFallbacks)) {
            break;
        }
        name = next->instead;
    }
    return Exact("neutral");
}

void MascotPack::Decode(size_t index, uint32_t* pixels) const {
    const Sprite& s = sprites_[index];
    const uint8_t* in = data_ + s.offset;
    const uint8_t* end = in + s.size;
    uint32_t colors[16];
    for (auto& color : colors) {
        const uint32_t a = in[3];
        color = a << 24 | (in[2] * a + 127) / 255 << 16 | (in[1] * a + 127) / 255 << 8 |
                (in[0] * a + 127) / 255;
        in += 4;
    }
    const size_t count = static_cast<size_t>(s.width) * s.height;
    size_t at = 0;
    while (in < end && at < count) {
        const size_t run = std::min<size_t>((*in >> 4) + 1, count - at);
        std::fill_n(pixels + at, run, colors[*in & 15]);
        at += run;
        in++;
    }
    std::fill(pixels + at, pixels + count, 0);
}
