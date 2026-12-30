// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Snow and rain, drawn into a see-through picture of 1280x480. No input or output: main.cpp shows it, tests/test_sky.cpp looks at it.
// The same look as ../weather-preview/index.html.
//
// Pixels are 0xAARRGGBB with the colour already multiplied by alpha. Where two things meet the stronger one stays, so nothing is ever read from
// the screen's memory, which is slow to read. The picture is kept in ordinary memory; the screen's two buffers get only the tiles of 32x16
// that changed.
#ifndef SNOW_RAIN_SKY_HPP
#define SNOW_RAIN_SKY_HPP
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "shared.hpp"

namespace sky {
enum { kW = 1280, kH = 480, kTileW = 32, kTileH = 16, kAcross = kW / kTileW, kDown = kH / kTileH, kTiles = kAcross * kDown };

class Canvas {
public:
    explicit Canvas(bool plain = false) : plain_(plain) { memset(px, 0, sizeof px); memset(now_, 0, sizeof now_); memset(in_, 1, sizeof in_); }
    // alpha 0 to 255
    void dot(int x, int y, int a, uint32_t rgb) {
        if (a <= 0 || x < 0 || y < 0 || x >= kW || y >= kH) return;
        if (a > 255) a = 255;
        uint32_t& p = px[y][x];
        if ((p >> 24) >= (uint32_t)a) return;
        p = plain_ ? (uint32_t)a << 24 | rgb
                   : (uint32_t)a << 24 | ((rgb >> 16 & 255) * a / 255) << 16 | ((rgb >> 8 & 255) * a / 255) << 8 | (rgb & 255) * a / 255;
        now_[y / kTileH * kAcross + x / kTileW] = 1;
    }
    // between the pixels
    void soft(float x, float y, float a, uint32_t rgb) {
        const int ix = (int)floorf(x), iy = (int)floorf(y);
        const float fx = x - ix, fy = y - iy;
        dot(ix, iy, (int)(a * (1 - fx) * (1 - fy)), rgb);
        dot(ix + 1, iy, (int)(a * fx * (1 - fy)), rgb);
        dot(ix, iy + 1, (int)(a * (1 - fx) * fy), rgb);
        dot(ix + 1, iy + 1, (int)(a * fx * fy), rgb);
    }
    void begin() {                                      // the picture before goes
        for (int t = 0; t < kTiles; ++t)
            if (now_[t]) for (int y = 0; y < kTileH; ++y) memset(&px[t / kAcross * kTileH + y][t % kAcross * kTileW], 0, kTileW * 4);
        memset(now_, 0, sizeof now_);
    }
    // Brings one of the two buffers of the screen up to date. Returns the tiles copied.
    int copyTo(int which, uint32_t* to) {
        int n = 0;
        for (int t = 0; t < kTiles; ++t) {
            if (!now_[t] && !in_[which][t]) continue;
            const int y0 = t / kAcross * kTileH, x0 = t % kAcross * kTileW;
            for (int y = 0; y < kTileH; ++y) memcpy(to + (y0 + y) * kW + x0, &px[y0 + y][x0], kTileW * 4);
            in_[which][t] = now_[t];
            ++n;
        }
        return n;
    }
    void freshBuffers() { memset(in_, 1, sizeof in_); }  // a new window: nothing is known about what they hold
    uint32_t px[kH][kW];

private:
    bool plain_;
    unsigned char now_[kTiles], in_[2][kTiles];
};

class Sky {
public:
    explicit Sky(uint32_t seed = 1) : kind_(kNothing), amount_(kNormal), full_(false), n_(0), nBeads_(0), ring_(0), level_(0), clock_(0), seed_(seed ? seed : 1) {}
    void set(int kind, int amount, bool full) {
        full_ = full;
        if (kind == kind_ && amount == amount_) return;
        kind_ = kind;
        amount_ = amount < 0 || amount >= kAmounts ? (int)kNormal : amount;
        static const int kCount[2][kAmounts] = {{70, 150, 300}, {60, 140, 280}};
        n_ = kind == kNothing ? 0 : kCount[kind == kRain][amount_];
        nBeads_ = kind == kRain ? n_ / 5 : 0;
        for (int i = 0; i < n_; ++i) kind == kSnow ? flake(bits_[i], true) : streak(bits_[i], true);
        for (int i = 0; i < nBeads_; ++i) bead(beads_[i]);
        for (int i = 0; i < kRings; ++i) rings_[i].t = 1;
        memset(drift_, 0, sizeof drift_);
        ring_ = 0;
    }
    void hide() { level_ = 0; }                          // at once; it comes back softly
    float level() const { return level_; }
    int count() const { return n_; }

    // falling: come or stay, else fade away
    void move(float dt, bool falling) {
        if (dt > .1f) dt = .1f;
        clock_ += dt;
        if (clock_ > 6283.f) clock_ = 0;
        level_ = falling ? less(1.f, level_ + dt / 1.2f) : more(0.f, level_ - dt / .4f);
        if (kind_ == kSnow) {
            const float wind = 10 * sinf(clock_ * .23f) + 6;
            for (int i = 0; i < n_; ++i) {
                Bit& p = bits_[i];
                p.y += p.v * dt;
                p.x += wind * (.3f + p.z) * dt;
                if (p.y <= kH - 3) continue;
                const int c = (int)(p.x / 8 + .5f);
                for (int k = -3; k <= 3; ++k)
                    if (c + k >= 0 && c + k < kDrift) drift_[c + k] = less(11.f, drift_[c + k] + .035f * p.r * (1 - (k < 0 ? -k : k) / 4.f));
                flake(p, false);
            }
        } else if (kind_ == kRain) {
            for (int i = 0; i < n_; ++i) {
                Bit& p = bits_[i];
                p.y += p.v * dt;
                p.x -= p.v * .13f * dt;
                if (p.y <= kH - 6) continue;
                if (p.z > .35f) { Ring& r = rings_[ring_]; ring_ = (ring_ + 1) % kRings; r.x = p.x; r.y = rnd(kH - 16, kH - 4); r.t = 0; }
                streak(p, false);
            }
            for (int i = 0; i < kRings; ++i) rings_[i].t += dt;
            for (int i = 0; i < nBeads_; ++i) {
                Bead& d = beads_[i];
                d.age += dt;
                d.wait -= dt;
                if (d.wait < 0) { d.v = less(210.f, d.v + 170 * dt); d.y += d.v * dt; d.tail = less(46.f, d.tail + d.v * dt * .5f); }
                if (d.y > kH + 50) bead(d);
            }
        }
    }

    void draw(Canvas& c) const {
        c.begin();
        if (level_ <= 0) return;
        const uint32_t white = 0xF6F9FC, wet = 0xCFE2F5;
        if (kind_ == kSnow) {
            for (int i = 0; i < n_; ++i) {
                const Bit& p = bits_[i];
                const float x = p.x + sinf(clock_ * p.w + p.ph) * p.sway;
                blob(c, x, p.y, p.r, p.r, 255 * p.a * level_ * overText(x, p.y), white, true);
            }
            for (int x = 0; x < kW; ++x) {
                const int k = x / 8;
                const float h = drift_[k] + (drift_[k + 1] - drift_[k]) * (x % 8) / 8.f, a = 204 * level_;
                const int whole = (int)h;
                for (int y = 0; y < whole; ++y) c.dot(x, kH - 1 - y, (int)a, white);
                c.dot(x, kH - 1 - whole, (int)(a * (h - whole)), white);
            }
        } else if (kind_ == kRain) {
            for (int i = 0; i < n_; ++i) {
                const Bit& p = bits_[i];
                const float a = 255 * p.a * level_ * less(overText(p.x, p.y), overText(p.x + p.r * .13f, p.y - p.r)), half = .5f + p.z * .6f;
                for (int k = 0; k <= (int)p.r; ++k) {     // a slanted line, soft at its sides
                    const float x = p.x + k * .13f;
                    for (int q = (int)floorf(x - half); q <= (int)floorf(x + half) + 1; ++q) {
                        const float side = half + .5f - (q > x ? q - x : x - q);
                        if (side > 0) c.dot(q, (int)p.y - k, (int)(a * less(1.f, side)), wet);
                    }
                }
            }
            for (int i = 0; i < kRings; ++i) {
                const Ring& r = rings_[i];
                if (r.t >= .35f) continue;
                for (int k = 0; k < 28; ++k)
                    c.soft(r.x + cosf(k * .2244f) * (2 + r.t * 26), r.y + sinf(k * .2244f) * (1 + r.t * 7), 115 * (1 - r.t / .35f) * level_, wet);
            }
            for (int i = 0; i < nBeads_; ++i) {
                const Bead& d = beads_[i];
                const float a = 255 * less(1.f, d.age) * level_;
                for (int y = 0; y < (int)d.tail; ++y)
                    for (int x = (int)(d.x - d.r / 2); x <= (int)(d.x + d.r / 2); ++x) c.dot(x, (int)d.y - y, (int)(.16f * a), wet);
                blob(c, d.x, d.y, d.r, d.r * 1.25f, .4f * a, 0xBCD3E8, false);
                c.soft(d.x - d.r * .3f, d.y - d.r * .4f, .85f * a, 0xFFFFFF);
            }
        }
    }

    // How strong it may be here: faint over the rows on the left and over the line at the top, unless the owner wants it everywhere.
    float overText(float x, float y) const {
        if (full_) return 1;
        const float right = ease((x - 440) / 130), bar = ease((68 - y) / 14), bottom = ease((y - 455) / 12);
        return .16f + .84f * more(right, bottom) * (1 - .85f * bar);
    }

private:
    enum { kMost = 300, kBeads = 60, kRings = 64, kDrift = kW / 8 + 1 };
    struct Bit { float z, x, y, r, v, a, sway, w, ph; };  // a flake; or a streak, r is its length
    struct Bead { float x, y, r, v, wait, tail, age; };   // a drop on the glass
    struct Ring { float x, y, t; };

    static float less(float a, float b) { return a < b ? a : b; }
    static float more(float a, float b) { return a > b ? a : b; }
    static float ease(float t) { t = more(0.f, less(1.f, t)); return t * t * (3 - 2 * t); }
    float rnd(float a, float b) {
        seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5;
        return a + (b - a) * (float)(seed_ >> 8) / 16777216.f;
    }
    void flake(Bit& p, bool anywhere) {
        p.z = powf(rnd(0, 1), 1.8f);                      // 0 far, 1 near: few near ones
        p.x = rnd(-60, kW + 60);
        p.y = anywhere ? rnd(-20, kH - 4) : rnd(-40, -10);
        p.r = 2 + p.z * 8; p.v = 26 + p.z * 74; p.a = .35f + .5f * p.z;
        p.sway = 8 + p.z * 20; p.w = rnd(.5f, 1.3f); p.ph = rnd(0, 6.28f);
    }
    void streak(Bit& p, bool anywhere) {
        p.z = rnd(0, 1);
        p.x = rnd(0, kW + 120);
        p.y = anywhere ? rnd(-40, kH - 8) : rnd(-120, -20);
        p.r = 12 + p.z * 30; p.v = 560 + p.z * 620; p.a = .14f + .32f * p.z;
        p.sway = p.w = p.ph = 0;
    }
    void bead(Bead& d) { d.x = rnd(570, kW - 10); d.y = rnd(66, kH - 80); d.r = rnd(1.4f, 3.4f); d.wait = rnd(1, 9); d.v = d.tail = d.age = 0; }
    static void blob(Canvas& c, float x, float y, float rx, float ry, float a, uint32_t rgb, bool faded) {
        if (a < 1) return;
        for (int j = (int)floorf(y - ry); j <= (int)(y + ry) + 1; ++j)
            for (int i = (int)floorf(x - rx); i <= (int)(x + rx) + 1; ++i) {
                const float dx = (i - x) / rx, dy = (j - y) / ry, d = dx * dx + dy * dy;
                if (d < 1) c.dot(i, j, (int)(faded ? a * less(1.f, 1.3f * (1 - d)) : a), rgb);
            }
    }

    int kind_, amount_;
    bool full_;
    int n_, nBeads_, ring_;
    float level_, clock_;
    uint32_t seed_;
    Bit bits_[kMost];
    Bead beads_[kBeads];
    Ring rings_[kRings];
    float drift_[kDrift];
};
}  // namespace sky
#endif
