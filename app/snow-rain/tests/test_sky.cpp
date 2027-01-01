// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The drawing (sky.hpp) and the rules (rules.hpp) on the PC. test_sky snow|rain FOLDER: also writes pictures there, 1280x480.
#include <stdlib.h>
#include <string>
#include "../src/rules.hpp"
#include "../src/sky.hpp"
using namespace sky;
static int g_checks = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static Canvas c;
static uint32_t screen[2][kH][kW];
static int lit(int x0, int y0, int x1, int y1, unsigned& most) {
    int n = 0;
    most = 0;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) { const unsigned a = c.px[y][x] >> 24; if (a) ++n; if (a > most) most = a; }
    return n;
}
static void save(const char* folder, const char* name) {
    FILE* f = fopen((std::string(folder) + "/" + name + ".bgra").c_str(), "wb");
    CHECK(f && fwrite(c.px, sizeof c.px, 1, f) == 1);
    fclose(f);
}

static void drawing(int kind, const char* folder) {
    static const char* const kNames[2][kAmounts] = {{"snow-light", "snow-normal", "snow-heavy"}, {"rain-light", "rain-normal", "rain-heavy"}};
    memset(screen, 0x55, sizeof screen);                    // the screen's memory is not empty at first
    for (int amount = 0; amount < kAmounts; ++amount) for (int full = 0; full < 2; ++full) {
        static Sky s(12345);
        s = Sky(12345 + amount);
        s.set(kind, amount, full != 0);
        int tiles = 0, frames = 0;
        for (int i = 0; i < 25 * 40; ++i) {
            s.move(.04f, true);
            s.draw(c);
            tiles += c.copyTo(i & 1, &screen[i & 1][0][0]);
            ++frames;
            if (i % 50 < 2) CHECK(!memcmp(screen[i & 1], c.px, sizeof c.px));      // the tiles together are the whole picture
        }
        unsigned left, right, line, foot;
        lit(0, 70, 430, 450, left);
        const int n = lit(600, 80, kW, 440, right);
        lit(0, 0, kW, 50, line);
        lit(0, kH - 4, kW, kH, foot);
        CHECK(n > 200 && right > 60 && foot > 30);
        if (!full) CHECK(left <= 48 && line <= 80);         // the text under it can be read
        else CHECK(left > (kind == kSnow ? 90u : 50u));
        bool sound = true;
        for (int y = 0; y < kH; ++y) for (int x = 0; x < kW; ++x) {
            const uint32_t p = c.px[y][x], a = p >> 24;
            sound = sound && (p >> 16 & 255) <= a && (p >> 8 & 255) <= a && (p & 255) <= a;     // colour times alpha
        }
        CHECK(sound);
        printf("%-12s %s: %3d of %d tiles a picture\n", kNames[kind - 1][amount], full ? "full " : "faint", tiles / frames, (int)kTiles);
        if (folder) save(folder, full ? (std::string(kNames[kind - 1][amount]) + "-full").c_str() : kNames[kind - 1][amount]);
        for (int i = 0; i < 11; ++i) s.move(.04f, false);
        CHECK(s.level() == 0);
        s.draw(c);
        unsigned any;
        CHECK(lit(0, 0, kW, kH, any) == 0);
        s.move(.04f, true);
        CHECK(s.level() > 0 && s.level() < .05f);
        s.hide();
        CHECK(s.level() == 0);
    }
    Canvas* plain = new Canvas(true);
    plain->dot(5, 5, 128, 0xF6F9FC);
    CHECK(plain->px[5][5] == 0x80F6F9FCu);
    plain->dot(-1, 5, 9, 0); plain->dot(kW, 5, 9, 0); plain->dot(5, kH, 9, 0); plain->dot(5, -1, 9, 0);
    delete plain;
    static Sky odd(0);                                      // values that no page sends
    odd.set(kRain, 99, false); CHECK(odd.count() == 140);
    odd.move(100, true); odd.draw(c);
    odd.set(kNothing, 0, false); CHECK(odd.count() == 0);
    odd.move(100, true); odd.draw(c);
}

struct Case {
    Rules r; Want w; Car car; uint32_t ms;
    Case() : ms(1000) { w.kind = kSnow; w.gear = kGearPark; w.pdc = 0; w.speed = 0; car.most = true; car.gear = kUnknown; car.camera = car.phone = false; }
    State after(uint32_t d) { State s = kStarting; for (uint32_t t = 0; t < d; t += 40) { ms += 40; s = r.now(w, car, ms); } return s; }
    State at() { return after(40); }
};
static void rules() {
    { Case c; CHECK(c.at() == kStarting); CHECK(c.after(1900) == kStarting); CHECK(c.after(200) == kFalling); }
    { Case c; c.after(3000); c.w.gear = kGearReverse; CHECK(c.at() == kInReverse); c.w.gear = 4; CHECK(c.at() == kInReverse); CHECK(c.after(2100) == kFalling); }
    { Case c; c.after(3000); c.car.gear = kGearReverse; CHECK(c.at() == kInReverse); }                        // the network's word alone
    { Case c; c.after(3000); c.w.gear = kGearReverse; c.car.gear = kGearPark; CHECK(c.at() == kInReverse); }   // and iDrive's alone
    { Case c; c.after(3000); c.w.pdc = 1; CHECK(c.at() == kParking); c.w.pdc = 0; CHECK(c.after(1900) == kParking); CHECK(c.after(300) == kFalling); }
    { Case c; c.w.gear = 4; c.w.pdc = 1; CHECK(c.after(30000) == kParking); }                                  // not in P: for as long as the car says so
    { Case c; c.after(3000); c.w.gear = kGearReverse; c.after(200); c.w.pdc = 1; c.after(4000); c.w.gear = 1; CHECK(c.after(800) == kParking);      // discussion 12
      c.w.gear = kGearPark; CHECK(c.after(4800) == kParking); CHECK(c.after(400) == kFalling); CHECK(c.after(100000) == kFalling);
      c.w.pdc = 2; CHECK(c.after(100) == kFalling); c.w.pdc = 1; CHECK(c.at() == kParking); CHECK(c.after(30000) == kParking);      // opened in P
      c.w.pdc = 2; CHECK(c.after(2100) == kFalling); }
    { Case c; c.w.pdc = 1; CHECK(c.after(4800) == kParking); CHECK(c.after(400) == kFalling);                  // the program starts while the car says so
      c.w.gear = 4; CHECK(c.at() == kParking); c.w.gear = kGearReverse; CHECK(c.at() == kInReverse); }
    { Case c; c.w.pdc = 1; c.car.gear = 4; CHECK(c.after(30000) == kParking); }                               // the network says D: not in P
    { Case c; c.w.pdc = 1; c.w.gear = kUnknown; c.car.gear = kGearPark; CHECK(c.after(30000) == kParking); }
    { Case c; c.w.pdc = 1; c.after(6000); c.car.camera = true; CHECK(c.at() == kCamera); }
    { Case c; c.ms = 0xFFFFF000u; c.w.pdc = 1; CHECK(c.after(5300) == kFalling); }
    { Case c; c.after(3000); c.car.camera = true; CHECK(c.at() == kCamera); }
    { Case c; c.after(3000); c.car.phone = true; CHECK(c.at() == kPhone); }
    { Case c; c.w.gear = kUnknown; CHECK(c.after(5000) == kNoGear); }
    { Case c; c.w.gear = 0; CHECK(c.after(5000) == kNoGear); }
    { Case c; c.car.most = false; CHECK(c.after(5000) == kFalling); c.w.gear = 4; CHECK(c.at() == kNoCar); }   // without the network only in P
    { Case c; c.car.most = false; c.car.gear = kGearPark; c.w.gear = kUnknown; CHECK(c.after(5000) == kNoGear); }
    { Case c; c.w.gear = 4; c.w.speed = 0; CHECK(c.after(2900) == kDriving); CHECK(c.after(2300) == kFalling);
      c.w.speed = 4; CHECK(c.after(5000) == kFalling); c.w.speed = 6; CHECK(c.at() == kDriving); c.w.speed = 4; CHECK(c.after(20000) == kDriving);
      c.w.speed = 1; CHECK(c.after(2000) == kDriving); CHECK(c.after(3300) == kFalling); }
    { Case c; c.w.gear = 4; c.w.speed = kUnknown; CHECK(c.after(20000) == kDriving); }                        // speed not known: as if driving
    { Case c; c.w.gear = 4; c.w.speed = 120; c.w.whileDriving = 1; CHECK(c.after(3000) == kFalling); c.car.gear = kGearReverse; CHECK(c.at() == kInReverse); }
    { Case c; c.w.kind = kNothing; CHECK(c.after(3000) == kDry); }
    { Case c; c.ms = 0xFFFFF000u; CHECK(c.after(8000) == kFalling); }                                         // the clock goes round
    Want w; w.on = 1; w.kind = 2; w.gear = 4; w.speed = 33; w.pdc = 0; w.ms = 77;
    Want r; CHECK(put(w) && get(r) && r.on == 1 && r.kind == 2 && r.gear == 4 && r.speed == 33 && r.ms == 77 && r.whileDriving == 0);
    Status s; s.ms = 5; s.state = kPhone; s.perSecond = 24;
    Status q; CHECK(put(s) && get(q) && q.state == kPhone && q.perSecond == 24 && q.ms == 5);
}
int main(int argc, char** argv) {
    const int kind = argc > 1 && *argv[1] == 'r' ? kRain : kSnow;
    if (kind == kSnow) rules();
    drawing(kind, argc > 2 ? argv[2] : NULL);
    printf("test_sky %s: %d checks OK\n", kind == kRain ? "rain" : "snow and rules", g_checks);
}
