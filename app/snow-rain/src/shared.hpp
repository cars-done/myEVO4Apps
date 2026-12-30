// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// What the menu entry (nbt_snow_rain_app.cpp) and the program (nbt-snow-rain) tell each other: two small files in RAM, one line each, in the
// form of ../../car-control/src/shared.hpp.
#ifndef SNOW_RAIN_SHARED_HPP
#define SNOW_RAIN_SHARED_HPP
#include "../../car-control/src/shared.hpp"

namespace sky {
using control::fresh;
static const char kWantFile[] = CAR_CONTROL_RAM "nbt-snow-rain-want";
static const char kStatusFile[] = CAR_CONTROL_RAM "nbt-snow-rain-status";
const int kUnknown = -1;

enum Kind { kNothing, kSnow, kRain };
enum Amount { kLight, kNormal, kHeavy, kAmounts };
// What the program does now; the order is that of the texts in make_snow_rain_page.py.
enum State { kStarting, kFalling, kDry, kInReverse, kParking, kCamera, kDriving, kPhone, kNoGear, kNoCar, kNoWindow, kStates };

struct Want {                       // gear, pdc, speed: iDrive's own car data, kUnknown before the first word
    uint32_t ms;
    int on, kind, amount, full, whileDriving, gear, pdc, speed;
    Want() : ms(0), on(0), kind(kNothing), amount(kNormal), full(0), whileDriving(0), gear(kUnknown), pdc(kUnknown), speed(kUnknown) {}
};
struct Status {
    uint32_t ms;
    int state, perSecond;           // pictures in the last second
    Status() : ms(0), state(kStarting), perSecond(0) {}
};
inline bool put(const Want& w) {
    const int v[8] = {w.on, w.kind, w.amount, w.full, w.whileDriving, w.gear, w.pdc, w.speed};
    return control::putLine(kWantFile, w.ms, v, 8);
}
inline bool get(Want& w) {
    int v[8];
    uint32_t ms;
    if (!control::getLine(kWantFile, ms, v, 8)) return false;
    w.ms = ms; w.on = v[0]; w.kind = v[1]; w.amount = v[2]; w.full = v[3]; w.whileDriving = v[4]; w.gear = v[5]; w.pdc = v[6]; w.speed = v[7];
    return true;
}
inline bool put(const Status& s) { const int v[2] = {s.state, s.perSecond}; return control::putLine(kStatusFile, s.ms, v, 2); }
inline bool get(Status& s) {
    int v[2];
    uint32_t ms;
    if (!control::getLine(kStatusFile, ms, v, 2)) return false;
    s.ms = ms; s.state = v[0]; s.perSecond = v[1];
    return true;
}
}  // namespace sky
#endif
