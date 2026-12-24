// The one place where the size of the code matters less than its speed.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif

#include "mascot_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

using mascot::Pose;
using Role = MascotPack::Role;

namespace {
constexpr float kScale = 1.15f;  // Of layered mascots; leaves room above the head for hats and hops
constexpr int kGroundFromBottom = 3;
constexpr int kHeadroom = 17;       // For the status bar
constexpr uint32_t kBlendMs = 220;  // From the old pose into the new one
constexpr uint32_t kBlinkMs = 100;  // The eyes close while the expression changes
constexpr size_t kCacheBytes = 224 * 1024;
constexpr int kBarWidth = 7, kBarStep = 10, kBarHeight = 52;

float Radians(float degrees) { return degrees * 0.01745329f; }

uint16_t To565(uint32_t r, uint32_t g, uint32_t b) {
    return (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3;
}

// Lays a colour that is already multiplied by its alpha over a pixel.
uint16_t Over(uint32_t color, uint16_t under) {
    const uint32_t left = 255 - (color >> 24);
    if (left == 0) {
        return To565(color & 0xFF, color >> 8 & 0xFF, color >> 16 & 0xFF);
    }
    const uint32_t r = (color & 0xFF) + ((under >> 8 & 0xF8) * left >> 8);
    const uint32_t g = (color >> 8 & 0xFF) + ((under >> 3 & 0xFC) * left >> 8);
    const uint32_t b = (color >> 16 & 0xFF) + ((under << 3 & 0xF8) * left >> 8);
    return To565(std::min<uint32_t>(r, 255), std::min<uint32_t>(g, 255),
                 std::min<uint32_t>(b, 255));
}

// Shortens from..to to where start + (x - origin) * step lies within -1..size, in 16.16.
void Narrow(int start, int step, int size, int origin, int& from, int& to) {
    const int low = -65536, high = size << 16;
    if (step == 0) {
        if (start < low || start >= high) {
            to = from;
        }
        return;
    }
    const float enter = static_cast<float>((step > 0 ? low : high) - start) / step;
    const float leave = static_cast<float>((step > 0 ? high : low) - start) / step;
    from =
        std::max(from, origin + static_cast<int>(std::floor(std::clamp(enter, -1000.0f, 1000.0f))));
    to = std::min(to,
                  origin + static_cast<int>(std::ceil(std::clamp(leave, -1000.0f, 1000.0f))) + 1);
}
}  // namespace

MascotEngine::MascotEngine(int width, int height)
    : width_(width), height_(height), front_(width * height), back_(width * height) {}

bool MascotEngine::Load(const uint8_t* data, size_t size) {
    cache_.clear();
    cached_bytes_ = 0;
    clip_ = nullptr;
    face_ = nullptr;
    return pack_.Load(data, size);
}

void MascotEngine::Play(const mascot::Clip* clip, uint32_t now_ms) {
    if (clip == nullptr || clip == clip_) {
        return;
    }
    clip_ = clip;
    face_ = pack_.Find(clip->face);
    from_ = pose_;
    started_ms_ = now_ms;
}

const uint32_t* MascotEngine::Pixels(uint16_t sprite) {
    clock_++;
    for (auto& item : cache_) {
        if (item.sprite == sprite) {
            item.used = clock_;
            return item.pixels.get();
        }
    }
    const auto& info = pack_.sprite(sprite);
    const size_t bytes = static_cast<size_t>(info.width) * info.height * 4;
    const auto drop_oldest = [this]() {
        auto oldest =
            std::min_element(cache_.begin(), cache_.end(),
                             [](const Cached& a, const Cached& b) { return a.used < b.used; });
        cached_bytes_ -= oldest->bytes;
        cache_.erase(oldest);
    };
    while (!cache_.empty() && cached_bytes_ + bytes > kCacheBytes) {
        drop_oldest();
    }
    // Music and speech may have taken the memory. A missing picture is better than a restart.
    auto* pixels = static_cast<uint32_t*>(std::malloc(bytes));
    while (pixels == nullptr && !cache_.empty()) {
        drop_oldest();
        pixels = static_cast<uint32_t*>(std::malloc(bytes));
    }
    if (pixels == nullptr) {
        return nullptr;
    }
    pack_.Decode(sprite, pixels);
    cached_bytes_ += bytes;
    cache_.push_back({sprite, clock_, bytes, {pixels, std::free}});
    return pixels;
}

void MascotEngine::Arrange(const Input& in) {
    const uint32_t age = in.now_ms - started_ms_;
    pose_ = mascot::Sample(clip_->motion,
                           static_cast<float>(age % clip_->period_ms) / clip_->period_ms);
    if (age < kBlendMs) {
        const float u = static_cast<float>(age) / kBlendMs;
        pose_ = Pose::Mix(from_, pose_, u * u * (3 - 2 * u));
    }
    Pose pose = pose_;
    pose.stretch *= 1.0f - 0.10f * in.beat;
    pose.arm_left += 14 * in.beat;
    pose.arm_right += 14 * in.beat;
    const bool blink = in.blink || age < kBlinkMs;

    const float c = std::cos(Radians(pose.tilt)), s = std::sin(Radians(pose.tilt));
    const float ground_x = width_ / 2.0f, ground_y = height_ - kGroundFromBottom - in.lift;
    const float zoom = (ground_y - kHeadroom) / (height_ - kGroundFromBottom - kHeadroom);
    floor_ = height_ - std::lround(in.lift);
    draws_.clear();
    const auto* layers = pack_.layers(*face_);
    for (int i = 0; i < face_->count; i++) {
        const auto& layer = layers[i];
        const bool shadow = layer.role == Role::kShadow;
        const float scale = (layer.role == Role::kFrames ? 1.0f : kScale) * zoom;
        // The shadow stays on the ground and shrinks while the body is in the air.
        const float grow = shadow ? 1.0f + pose.y / 40 : 1.0f;
        const float wide = scale * (1.0f + (1.0f - pose.stretch) * 0.8f) * grow;
        const float tall = scale * (shadow ? grow : pose.stretch);
        const float tilt_c = shadow ? 1 : c, tilt_s = shadow ? 0 : s;

        uint16_t sprite = layer.sprite;
        float x = layer.x, y = layer.y, angle = 0, mirror = 1;
        switch (layer.role) {
            case Role::kEyes:
                x += in.gaze_x;
                y += in.gaze_y;
                sprite = blink && layer.second != MascotPack::kNone ? layer.second : sprite;
                break;
            case Role::kMouth:
                x += in.gaze_x * 0.6f;
                y += in.gaze_y * 0.6f;
                if (in.mouth > 0 && layer.second != MascotPack::kNone) {
                    sprite = in.mouth > 1 && layer.third != MascotPack::kNone ? layer.third
                                                                              : layer.second;
                }
                break;
            case Role::kArmLeft:
                angle = layer.angle + pose.arm_left;
                mirror = -1;
                break;
            case Role::kArmRight:
                angle = layer.angle + pose.arm_right;
                break;
            case Role::kProp:
                y += pose.prop;
                break;
            case Role::kFrames:
                sprite += age / layer.third % layer.second;
                break;
            default:
                break;
        }
        const float ac = std::cos(Radians(angle)), as = std::sin(Radians(angle));
        // Sprite axes: turned by the arm, squashed by the body, then tilted.
        const float ax = mirror * ac * wide, ay = -as * tall;
        const float bx = mirror * as * wide, by = ac * tall;
        const float px = x * wide, py = y * tall;
        Draw draw;
        draw.sprite = sprite;
        draw.x = std::lround((ground_x + pose.x + px * tilt_c - py * tilt_s) * 8);
        draw.y = std::lround((ground_y + (shadow ? 0 : pose.y) + px * tilt_s + py * tilt_c) * 8);
        draw.xx = std::lround((ax * tilt_c - ay * tilt_s) * 1024);
        draw.xy = std::lround((ax * tilt_s + ay * tilt_c) * 1024);
        draw.yx = std::lround((bx * tilt_c - by * tilt_s) * 1024);
        draw.yy = std::lround((bx * tilt_s + by * tilt_c) * 1024);
        draws_.push_back(draw);
    }
    bars_.clear();
    if (in.bars != nullptr) {
        for (int i = 0; i < kBars; i++) {
            bars_.push_back(std::lround(std::clamp(in.bars[i], 0.0f, 1.0f) * kBarHeight));
        }
    }
}

void MascotEngine::Blit(const Draw& d) {
    const auto& sprite = pack_.sprite(d.sprite);
    const float det =
        (static_cast<float>(d.xx) * d.yy - static_cast<float>(d.yx) * d.xy) / (1024.0f * 1024.0f);
    if (std::fabs(det) < 0.01f) {
        return;
    }
    const uint32_t* pixels = Pixels(d.sprite);
    if (pixels == nullptr) {
        return;
    }
    const int w = sprite.width, h = sprite.height;
    const float xx = d.xx / 1024.0f, xy = d.xy / 1024.0f, yx = d.yx / 1024.0f, yy = d.yy / 1024.0f;
    const float ox = d.x / 8.0f, oy = d.y / 8.0f;

    float left = 1e6f, right = -1e6f, top = 1e6f, bottom = -1e6f;
    for (int corner = 0; corner < 4; corner++) {
        const float u = (corner & 1 ? w : 0) - sprite.pivot_x,
                    v = (corner & 2 ? h : 0) - sprite.pivot_y;
        const float x = ox + u * xx + v * yx, y = oy + u * xy + v * yy;
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
    }
    const int x0 = std::max(0, static_cast<int>(std::floor(left))),
              x1 = std::min(width_, static_cast<int>(std::ceil(right)) + 1);
    const int y0 = std::max(0, static_cast<int>(std::floor(top))),
              y1 = std::min(height_, static_cast<int>(std::ceil(bottom)) + 1);

    // Walk the screen and look up the sprite, in 16.16 fixed point.
    const int du = std::lround(yy / det * 65536), dv = std::lround(-xy / det * 65536);
    const auto texel = [&](int u, int v) -> uint32_t {
        return static_cast<unsigned>(u) < static_cast<unsigned>(w) &&
                       static_cast<unsigned>(v) < static_cast<unsigned>(h)
                   ? pixels[v * w + u]
                   : 0;
    };
    for (int y = y0; y < y1; y++) {
        const float rx = x0 + 0.5f - ox, ry = y + 0.5f - oy;
        int u = std::lround(((rx * yy - ry * yx) / det + sprite.pivot_x - 0.5f) * 65536);
        int v = std::lround(((ry * xx - rx * xy) / det + sprite.pivot_y - 0.5f) * 65536);
        // Only the part of the row that meets the sprite
        int from = x0, to = x1;
        Narrow(u, du, w, x0, from, to);
        Narrow(v, dv, h, x0, from, to);
        u += (from - x0) * du;
        v += (from - x0) * dv;
        uint16_t* out = &back_[y * width_ + from];
        for (int x = from; x < to; x++, out++, u += du, v += dv) {
            const int iu = u >> 16, iv = v >> 16;
            uint32_t a, b, e, f;
            if (iu >= 0 && iv >= 0 && iu < w - 1 && iv < h - 1) {
                const uint32_t* at = pixels + iv * w + iu;
                a = at[0];
                b = at[1];
                e = at[w];
                f = at[w + 1];
            } else {
                a = texel(iu, iv);
                b = texel(iu + 1, iv);
                e = texel(iu, iv + 1);
                f = texel(iu + 1, iv + 1);
            }
            if ((a | b | e | f) == 0) {
                continue;
            }
            uint32_t color = a;
            if (a != b || a != e || a != f) {
                // Mix four neighbours, two colour channels at a time.
                const uint32_t fu = u >> 12 & 15, fv = v >> 12 & 15;
                const uint32_t wf = fu * fv, wb = fu * 16 - wf, we = fv * 16 - wf,
                               wa = 256 - wf - wb - we;
                constexpr uint32_t kMask = 0x00FF00FF;
                const uint32_t low =
                    ((a & kMask) * wa + (b & kMask) * wb + (e & kMask) * we + (f & kMask) * wf) >>
                        8 &
                    kMask;
                const uint32_t high = ((a >> 8 & kMask) * wa + (b >> 8 & kMask) * wb +
                                       (e >> 8 & kMask) * we + (f >> 8 & kMask) * wf) &
                                      ~kMask;
                color = low | high;
            }
            *out = Over(color, *out);
        }
    }
}

MascotEngine::Rect MascotEngine::Render(const Input& in) {
    if (!loaded() || clip_ == nullptr) {
        return {};
    }
    Arrange(in);
    if (draws_ == last_draws_ && bars_ == last_bars_ && floor_ == last_floor_ &&
        in.background == last_background_) {
        return {};
    }
    std::fill(back_.begin(), back_.end(),
              To565(in.background >> 16 & 0xFF, in.background >> 8 & 0xFF, in.background & 0xFF));
    for (size_t i = 0; i < bars_.size(); i++) {
        const int x = (width_ - kBars * kBarStep) / 2 + static_cast<int>(i) * kBarStep + 1;
        const uint16_t color = To565(60 + i * 10, 150 - i * 5, 200);
        for (int y = floor_ - bars_[i]; y < floor_; y++) {
            std::fill_n(&back_[y * width_ + x], kBarWidth, color);
        }
    }
    for (const auto& draw : draws_) {
        Blit(draw);
    }
    last_draws_ = draws_;
    last_bars_ = bars_;
    last_floor_ = floor_;
    last_background_ = in.background;

    int x0 = width_, x1 = -1, y0 = height_, y1 = -1;
    for (int y = 0; y < height_; y++) {
        const uint16_t* a = &back_[y * width_];
        const uint16_t* b = &front_[y * width_];
        const int first = std::mismatch(a, a + width_, b).first - a;
        if (first == width_) {
            continue;
        }
        int last = width_ - 1;
        while (a[last] == b[last]) {
            last--;
        }
        x0 = std::min(x0, first);
        x1 = std::max(x1, last);
        y0 = std::min(y0, y);
        y1 = y;
    }
    return x1 < 0 ? Rect{} : Rect{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
}

void MascotEngine::Commit(const Rect& changed) {
    for (int y = changed.y; y < changed.y + changed.height; y++) {
        const auto from = back_.begin() + y * width_ + changed.x;
        std::copy(from, from + changed.width, front_.begin() + y * width_ + changed.x);
    }
}
