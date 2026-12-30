// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Draws the pictures of Car Control's pages: solid shapes described by distance functions, lit like in a photo studio, on nothing.
//   render SCENE VARIANT WIDTH HEIGHT > picture.rgba     (8 bits each of red, green, blue, alpha; see make_art.py)
// Everything here is made for this project; no pictures or models of others are used.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <functional>
#include <string>
#include <thread>
#include <vector>

struct V { float x, y, z; };
static V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static V operator*(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float len(V a) { return sqrtf(dot(a, a)); }
static float len(float a, float b) { return sqrtf(a * a + b * b); }
static V unit(V a) { return a * (1 / len(a)); }
static float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float smooth(float a, float b, float v) { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }
static float smin(float a, float b, float k) { const float h = std::max(k - fabsf(a - b), 0.f) / k; return std::min(a, b) - h * h * k * .25f; }
const float kPi = 3.14159265f;

// ---- shapes ----
static float box2(float x, float y, float hx, float hy, float r) {
    const float a = fabsf(x) - hx + r, b = fabsf(y) - hy + r;
    return len(std::max(a, 0.f), std::max(b, 0.f)) + std::min(std::max(a, b), 0.f) - r;
}
static float box(V p, V h, float r) {
    const V q = {fabsf(p.x) - h.x + r, fabsf(p.y) - h.y + r, fabsf(p.z) - h.z + r};
    return len({std::max(q.x, 0.f), std::max(q.y, 0.f), std::max(q.z, 0.f)}) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.f) - r;
}
static float rod(V p, V a, V b, float r) {
    const V pa = p - a, ba = b - a;
    return len(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0, 1)) - r;
}
static float discZ(V p, float r, float h, float e) { return box2(len(p.x, p.y), p.z, r, h, e); }              // a cylinder around z; r: radius (box2 is symmetric)
static float tubeZ(V p, float r, float wall, float h, float e) { return box2(len(p.x, p.y) - r, p.z, wall, h, e); }
static float ringZ(V p, float r, float t) { return len(len(p.x, p.y) - r, p.z) - t; }
static V turnY(V p, float a) { const float c = cosf(a), s = sinf(a); return {c * p.x + s * p.z, p.y, -s * p.x + c * p.z}; }
static V turnZ(V p, float a) { const float c = cosf(a), s = sinf(a); return {c * p.x - s * p.y, s * p.x + c * p.y, p.z}; }
static V around(V p, int n) {                        // n times the same around z; the one at x > 0 is meant
    const float w = 2 * kPi / n, a = atan2f(p.y, p.x), k = floorf(a / w + .5f) * w, r = len(p.x, p.y);
    return {r * cosf(a - k), r * sinf(a - k), p.z};
}

// ---- the scene ----
struct Mat { V base; float metal, rough; V glow; };
typedef std::function<float(V)> Shape;
struct Thing { Shape f; V at; float reach; int mat; };
static std::vector<Thing> things;
static std::vector<Mat> mats;
static V eye, look;
static float zoom = 1;
static void add(int mat, V at, float reach, Shape f) { things.push_back({f, at, reach, mat}); }   // at, reach: a ball that has all of it in it

const V kBlue = {.10f, .42f, 1.f}, kNone = {0, 0, 0}, kRed = {1.f, .10f, .06f}, kAmber = {1.f, .36f, .04f};
enum { kSteel, kDark, kAlloy, kCast, kBlack, kWave1, kWave2, kWave3, kFlap, kCore, kHeat, kCopper, kTip, kEdge, kMats };

static void exhaust(float turn, bool waves) {
    auto in = [](V p) { return p; };
    for (int i = 0; i < 2; ++i) {
        const float x = i ? .95f : -.95f;
        add(kTip, {x, 0, -.9f}, 1.9f, [=](V p) {                     // the tip: double wall, rolled edge
            const V q = in(p) - V{x, 0, 0};
            const float cut = q.z + .12f * q.y;
            float d = std::max(tubeZ(q - V{0, 0, -1.f}, .74f, .035f, 1.4f, .01f), cut - .25f);
            d = std::min(d, len(len(q.x, q.y) - .735f, cut - .25f) - .055f);
            return std::min(d, tubeZ(q - V{0, 0, -1.25f}, .62f, .03f, 1.2f, .01f)) * .9f;
        });
        add(kDark, {x, 0, -2.6f}, 1.6f, [=](V p) { const V q = p - V{x, 0, -2.6f}; return smin(tubeZ(q, .62f, .05f, .75f, .02f), box2(len(q.x, q.y) - .7f, q.z, .06f, .05f, .02f), .05f); });
        add(kCopper, {x, 0, .27f}, .9f, [=](V p) { const V q = p - V{x, 0, 0}; return ringZ({q.x, q.y, q.z + .12f * q.y - .20f}, .668f, .012f); });
    }
    add(kFlap, {-.95f, 0, -.32f}, .75f, [=](V p) {                     // the flap turns around an upright shaft
        const V q = turnY(p - V{-.95f, 0, -.32f}, turn);
        float d = discZ(q, .575f, .022f, .012f);
        d = smin(d, rod(q, {0, -.57f, 0}, {0, .57f, 0}, .05f), .04f);
        for (int s = -1; s < 2; s += 2) d = std::min(d, len(q - V{0, s * .25f, .05f}) - .035f);
        return d;
    });
    add(kEdge, {-.95f, 0, -.32f}, .75f, [=](V p) { return ringZ(turnY(p - V{-.95f, 0, -.32f}, turn), .575f, .021f); });     // its edge, lit when held
    add(kBlack, {-.95f, 1.0f, -.32f}, .6f, [](V p) {                   // the motor on top
        const V q = p - V{-.95f, 1.0f, -.32f};
        return std::min(smin(box(q, {.3f, .15f, .24f}, .06f), box2(len(q.x + .02f, q.z), q.y - .17f, .16f, .05f, .02f), .03f), box2(len(q.x, q.z), q.y + .2f, .07f, .1f, .01f));
    });
    if (waves) for (int i = 0; i < 3; ++i)
        add(kWave1 + i, {-.95f, 0, .8f + i * .45f}, 1.3f, [=](V p) { return ringZ(p - V{-.95f, 0, .62f + i * .42f}, .66f + i * .17f, .016f); });
}

static void turbo() {
    const float a0 = -.4f;
    auto snail = [=](V q, float R, float r0, float r1) {
        float d = 9;
        const float r = len(q.x, q.y);
        float t = (atan2f(q.y, q.x) - a0) / (2 * kPi);
        t -= floorf(t);
        for (int k = 0; k < 2; ++k) {
            const float u = t + k - (k ? 1.f : 0.f), m = r0 + (r1 - r0) * u;
            d = std::min(d, len(r - (R + m * .55f), q.z) - m);
        }
        return d * .62f;
    };
    add(kAlloy, {0, 0, .3f}, 1.75f, [=](V p) {                         // compressor
        const V q = p - V{0, 0, .3f};
        float d = snail(q, .72f, .13f, .33f);
        const V o = turnZ(q, -a0);                                    // the way out
        d = smin(d, std::max(len(o.x - .9f, o.z) - .33f, fabsf(o.y + .55f) - .62f), .08f);
        d = std::min(d, std::max(len(o.x - .9f, o.z) - .4f, fabsf(o.y + 1.12f) - .06f));
        d = smin(d, box2(len(q.x, q.y) - .56f, q.z - .22f, .09f, .34f, .03f), .12f);
        d = std::max(d, -std::max(len(q.x, q.y) - (.47f + .06f * smooth(.35f, .56f, q.z)), -(q.z + .05f)));
        return std::max(d, -std::max(len(o.x - .9f, o.z) - .27f, o.y + .3f)) * .9f;
    });
    add(kSteel, {0, 0, .42f}, .6f, [](V p) {                           // its wheel: twelve twisted blades and the nut
        const V q = p - V{0, 0, .2f};
        const float h = clamp(q.z / .42f, 0, 1), hub = .1f + .3f * (1 - h) * (1 - h), r = len(q.x, q.y);
        float d = std::max(r - hub, fabsf(q.z - .2f) - .24f);
        const V s = around(turnZ(q, 1.5f * h * h + r * .6f), 12);
        d = std::min(d, std::max(std::max(fabsf(s.y) - .012f, r - .455f), fabsf(q.z - .2f) - .2f));
        return std::min(d, len(q - V{0, 0, .45f}) - .07f) * .5f;
    });
    add(kDark, {0, 0, -.35f}, .75f, [](V p) { const V q = p - V{0, 0, -.35f}; return std::min(discZ(q, .36f, .4f, .05f), discZ(q - V{0, 0, .12f}, .62f, .045f, .015f)); });
    add(kCast, {0, 0, -1.05f}, 1.75f, [=](V p) {                       // turbine side
        V q = p - V{0, 0, -1.05f};
        q.x = -q.x;
        float d = snail(q, .62f, .16f, .36f);
        const V o = turnZ(q, -a0);
        d = smin(d, box(o - V{.85f, -.6f, 0}, {.3f, .55f, .3f}, .1f), .1f);
        return std::min(d, box(o - V{.85f, -1.16f, 0}, {.42f, .06f, .4f}, .04f)) * .9f;
    });
    add(kHeat, {0, 0, -1.05f}, 1.5f, [](V p) { return ringZ(p - V{0, 0, -.66f}, .66f, .018f); });
    add(kCopper, {0, .55f, -.35f}, .8f, [](V p) { return std::min(rod(p, {.0f, .3f, -.35f}, {.05f, .85f, -.35f}, .05f), rod(p, {.05f, .85f, -.35f}, {-.35f, 1.12f, -.5f}, .05f)); });
}

static void filter() {
    auto shell = [](V p, float g) {                                    // around x: cone, can, cone
        const float a = fabsf(p.x), r = len(p.y, p.z), R = .78f - .43f * smooth(1.0f, 1.55f, a);
        return std::max(fabsf(r - R + g) - .03f, a - 1.95f) * .75f;
    };
    add(kSteel, {0, 0, 0}, 2.3f, [=](V p) {
        float d = shell(p, 0);
        const float r = len(p.y, p.z);
        for (int i = -1; i < 2; i += 2) d = smin(d, len(r - .795f, p.x - i * .98f) - .035f, .03f);
        d = std::max(d, -std::max(-p.z - p.y * .15f + .06f, std::max(-(p.y + .42f), fabsf(p.x) - .86f)));               // the window
        for (int i = -1; i < 2; i += 2) d = std::min(d, box2(len(p.y, p.z) - .39f, p.x - i * 1.92f, .1f, .04f, .02f));
        return d;
    });
    add(kCore, {0, 0, 0}, 1.2f, [](V p) {                               // the honeycomb, cut open
        const float r = len(p.y, p.z);
        float d = std::max(r - .7f, fabsf(p.x) - .82f);
        d = std::max(d, std::min(p.z - .2f, .0f + p.z - .2f));
        const float c = .085f;
        const float y = fabsf(p.y - c * roundf(p.y / c)) - .029f;
        const float plug = fabsf(p.x) - .74f;
        d = std::max(d, -std::max(std::max(y, .2f - .06f - p.z), plug));
        return d * .8f;
    });
    add(kHeat, {0, 0, 0}, 1.2f, [](V p) {                               // the soot channels' ground: glows while burning
        return box(p - V{0, 0, .05f}, {.73f, .6f, .08f}, .01f);
    });
    for (int i = -1; i < 2; i += 2) add(kCopper, {i * 1.25f, .75f, 0}, .6f, [=](V p) {
        const V q = p - V{i * 1.22f, .72f, 0};
        return std::min(box2(len(q.x, q.z), q.y, .075f, .14f, .015f), rod(q, {0, .1f, 0}, {i * .12f, .36f, -.1f}, .028f));
    });
}

// ---- light ----
static V sky(V d, float rough) {                       // big soft lamps in a dark room
    const float s = .06f + rough * .8f;
    auto soft = [&](V at, float wide, V c, float power) { const float k = dot(d, unit(at)); return c * (power * smooth(1 - wide - s, 1 - wide + s * .6f, k)); };
    V c = {.030f, .036f, .046f};
    c = c + V{.05f, .06f, .08f} * smooth(-.4f, 1, d.y);
    c = c + soft({-.55f, .8f, .55f}, .16f, {1, .97f, .92f}, 1.5f);
    c = c + soft({.95f, .35f, .1f}, .05f, {.55f, .75f, 1}, 1.1f);
    c = c + soft({.1f, .35f, -1}, .09f, {.5f, .7f, 1}, 1.2f);
    c = c + soft({.5f, -.7f, .6f}, .05f, {.4f, .55f, .9f}, .25f);
    const float bar = fabsf(d.y - .28f) + rough * .1f;                // a dark line at eye height: polished metal needs something to mirror
    return c * (.42f + .58f * smooth(.03f, .22f + rough * .3f, bar));
}
static float cast(V o, V d, float far, int& hit, bool any) {
    float best = far;
    hit = -1;
    for (size_t i = 0; i < things.size(); ++i) {
        const Thing& t = things[i];
        const V oc = o - t.at;
        const float b = dot(oc, d), c = dot(oc, oc) - t.reach * t.reach, h = b * b - c;
        if (h < 0) continue;
        const float r = sqrtf(h), out = std::min(best, -b + r);
        float at = std::max(0.f, -b - r);
        for (int n = 0; n < 220 && at < out; ++n) {
            const float s = t.f(o + d * at);
            if (s < .0007f) { best = at; hit = (int)i; if (any) return best; break; }
            at += s * .92f;
        }
    }
    return best;
}
static float all(V p) {
    float d = .5f;
    for (const Thing& t : things) if (len(p - t.at) < t.reach + d) d = std::min(d, t.f(p));
    return d;
}
static V slope(const Shape& f, V p) {
    const float e = .0012f;
    return unit({f(p + V{e, 0, 0}) - f(p - V{e, 0, 0}), f(p + V{0, e, 0}) - f(p - V{0, e, 0}), f(p + V{0, 0, e}) - f(p - V{0, 0, e})});
}
struct Px { V c, glow; float a; };
static Px trace(V o, V d) {
    Px px = {{0, 0, 0}, {0, 0, 0}, 0};
    int hit;
    const float at = cast(o, d, 60, hit, false);
    if (hit >= 0) {
        const V p = o + d * at, n = slope(things[hit].f, p);
        const Mat& m = mats[things[hit].mat];
        const float nv = std::max(0.f, -dot(n, d));
        const V r = d + n * (2 * nv);
        float ao = 1;
        for (int i = 1; i <= 4; ++i) { const float h = .035f * i * i; ao -= clamp((h - all(p + n * h)) / h, 0, 1) * .19f; }
        const V key = unit({-.55f, .8f, .55f});
        int none;
        const float lit = dot(n, key) > 0 ? cast(p + n * .01f, key, 6, none, true) < 6 ? .22f : 1.f : 0.f;
        const float f = m.metal + (1 - m.metal) * (.04f + .5f * powf(1 - nv, 5));
        const V soft = V{1, .97f, .92f} * (std::max(0.f, dot(n, key)) * lit * 1.1f) + V{.10f, .13f, .18f} * (.6f + .4f * n.y) + V{.18f, .28f, .45f} * std::max(0.f, dot(n, unit({.95f, .2f, -.3f})));
        const V shine = sky(r, m.rough) * (.35f + .65f * (lit > .5f ? 1 : .6f));
        V glow = m.glow;
        if (things[hit].mat == kCore || things[hit].mat == kHeat) {      // hottest in the middle: from dark red to yellow
            const float hot = expf(-(p.x + .12f) * (p.x + .12f) * 2.6f - (p.y + .03f) * (p.y + .03f) * 5.5f) * (.86f + .14f * sinf(p.x * 9 + sinf(p.y * 13) * 1.3f));
            glow = {glow.x * (.12f + 1.25f * hot), glow.y * (.05f + 2.4f * hot * hot), glow.z * hot};
        }
        px.c = (m.base * soft * (1 - m.metal) + shine * (m.metal > .5f ? m.base * (1 + powf(1 - nv, 4) * .5f) : V{1, 1, 1}) * f) * ao + glow * (.75f + .25f * nv);
        px.glow = glow;
        px.a = 1;
    }
    return px;
}

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    const std::string scene = argv[1], v = argv[2];
    const int W = atoi(argv[3]), H = atoi(argv[4]), S = 4;
    mats.assign(kMats, Mat{{.6f, .62f, .65f}, 1, .3f, kNone});
    mats[kSteel] = {{.74f, .76f, .80f}, 1, .12f, kNone};
    mats[kTip] = {{.60f, .60f, .61f}, 1, .05f, kNone};
    mats[kDark] = {{.20f, .22f, .26f}, 1, .35f, kNone};
    mats[kAlloy] = {{.66f, .69f, .74f}, 1, .28f, kNone};
    mats[kCast] = {{.36f, .37f, .40f}, 1, .55f, kNone};
    mats[kBlack] = {{.035f, .037f, .042f}, 0, .15f, kNone};
    mats[kCopper] = {{.85f, .50f, .28f}, 1, .3f, kNone};
    mats[kFlap] = {{.62f, .64f, .68f}, 1, .3f, kNone};
    mats[kHeat] = {{.10f, .10f, .11f}, 0, .6f, kNone};
    mats[kCore] = {{.20f, .18f, .17f}, 0, .9f, kNone};
    if (scene == "flap") {                      // auto, open, closed
        exhaust(v == "open" ? 1.52f : v == "closed" ? 0.f : .72f, v == "open");
        eye = {2.2f, 1.9f, 6.2f}; look = {-.22f, .10f, -.1f}; zoom = 3.25f;
        mats[kEdge] = mats[kFlap];
        if (v == "open") { mats[kEdge].glow = kBlue * 1.3f; for (int i = 0; i < 3; ++i) mats[kWave1 + i].glow = kBlue * (1.25f - i * .4f); }
        if (v == "closed") mats[kEdge].glow = kBlue * 1.5f;
    } else if (scene == "turbo") {
        turbo();
        eye = {2.9f, 1.5f, 5.0f}; look = {.02f, -.13f, -.3f}; zoom = 3.1f;
        mats[kHeat].glow = kAmber * .9f;
    } else if (scene == "filter") {                    // idle, burning
        filter();
        eye = {1.3f, 1.35f, 5.4f}; look = {0, .1f, 0}; zoom = 2.9f;
        if (v == "burning") { mats[kHeat].base = mats[kCore].base = {.02f, .012f, .01f}; mats[kHeat].glow = V{1.f, .17f, .0f} * 1.5f; mats[kCore].glow = V{.40f, .02f, 0} * .7f; }
    } else return 2;
    const V f = unit(look - eye), r = unit(cross(f, {0, 1, 0})), u = cross(r, f);
    std::vector<Px> sum(W * H);
    std::vector<std::thread> crew;
    const int n = 4;
    for (int k = 0; k < n; ++k) crew.emplace_back([&, k] {
        for (int y = k; y < H; y += n) for (int x = 0; x < W; ++x) {
            Px t = {{0, 0, 0}, {0, 0, 0}, 0};
            for (int i = 0; i < S * S; ++i) {
                const float px = (x + (i % S + .5f) / S - W * .5f) / (H * .5f), py = -(y + (i / S + .5f) / S - H * .5f) / (H * .5f);
                Px q = trace(eye, unit(f * zoom + r * px + u * py));
                auto map = [](float c) { return c <= 0 ? 0.f : powf(1 - expf(-c * 1.55f), 1 / 2.2f); };
                q.c = {map(q.c.x), map(q.c.y), map(q.c.z)};
                t.c = t.c + q.c * (q.a > 0 ? 1.f : 0.f) * q.a; t.glow = t.glow + q.glow; t.a += q.a;
            }
            const float w = 1.f / (S * S);
            sum[y * W + x] = {t.c * w, t.glow * w, t.a * w};
        }
    });
    for (auto& c : crew) c.join();
    // the light that lit parts throw around them
    std::vector<V> halo(W * H, V{0, 0, 0});
    const float sizes[2] = {W * .009f, W * .03f}, power[2] = {.42f, .34f};
    for (int s = 0; s < 2; ++s) {
        const int R = (int)(sizes[s] * 3);
        std::vector<float> g(R + 1);
        float all = 0;
        for (int i = 0; i <= R; ++i) all += (g[i] = expf(-i * i / (2 * sizes[s] * sizes[s]))) * (i ? 2 : 1);
        std::vector<V> t(W * H, V{0, 0, 0});
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) for (int i = -R; i <= R; ++i)
            if (x + i >= 0 && x + i < W) t[y * W + x] = t[y * W + x] + sum[y * W + x + i].glow * (g[abs(i)] / all);
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) for (int i = -R; i <= R; ++i)
            if (y + i >= 0 && y + i < H) halo[y * W + x] = halo[y * W + x] + t[(y + i) * W + x] * (g[abs(i)] / all * power[s] * (s ? 3.2f : 1.6f));
    }
    for (int i = 0; i < W * H; ++i) {
        const Px& p = sum[i];
        const V h = {1 - expf(-halo[i].x), 1 - expf(-halo[i].y), 1 - expf(-halo[i].z)};
        const float ha = std::max(h.x, std::max(h.y, h.z)), a = p.a + ha * (1 - p.a);
        const V c = p.c + h * (1 - p.a * .35f);        // premultiplied
        const float k = a > .003f ? 1 / a : 0;
        const unsigned char o[4] = {(unsigned char)(clamp(c.x * k, 0, 1) * 255 + .5f), (unsigned char)(clamp(c.y * k, 0, 1) * 255 + .5f),
                                    (unsigned char)(clamp(c.z * k, 0, 1) * 255 + .5f), (unsigned char)(clamp(a, 0, 1) * 255 + .5f)};
        fwrite(o, 1, 4, stdout);
    }
    return 0;
}
