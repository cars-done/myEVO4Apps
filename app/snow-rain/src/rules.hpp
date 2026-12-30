// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// When snow and rain may be on the screen. It goes at once and comes back late. Whatever is not known counts against it.
#ifndef SNOW_RAIN_RULES_HPP
#define SNOW_RAIN_RULES_HPP
#include "shared.hpp"

namespace sky {
enum { kGearReverse = 2, kGearPark = 3 };                      // MOST 05/228 and iDrive's driving.gear: the same numbers
enum { kDrivingFrom = 5, kStandingFrom = 2 };                  // km/h
enum { kBackMs = 2000, kStandingMs = 3000 };                   // clear for this long before it comes back

struct Car {
    bool most;          // the car's network is there: it tells gear and cameras
    int gear;           // from the network; kUnknown
    bool camera;        // side view or night vision
    bool phone;         // something other than iDrive lies on the screen: Android Auto, CarPlay
};

class Rules {
public:
    Rules() : driving_(true), slow_(false), slowMs_(0), clear_(false), clearMs_(0), last_(kStarting) {}
    State now(const Want& w, const Car& c, uint32_t ms) {
        const State s = why(w, c, ms);
        if (s != kFalling) { clear_ = false; last_ = s; return s; }
        if (!clear_) { clear_ = true; clearMs_ = ms; }
        return ms - clearMs_ >= (uint32_t)kBackMs ? kFalling : last_;
    }

private:
    State why(const Want& w, const Car& c, uint32_t ms) {
        const int gear = c.most && c.gear > 0 ? c.gear : w.gear;
        follow(w.speed, gear == kGearPark, ms);
        if (w.gear == kGearReverse || (c.most && c.gear == kGearReverse)) return kInReverse;       // either word is enough
        if (w.pdc == 1) return kParking;
        if (c.camera) return kCamera;
        if (gear <= 0) return kNoGear;
        if (!c.most && gear != kGearPark) return kNoCar;                                           // cameras would go unseen
        if (driving_ && !w.whileDriving) return kDriving;
        if (c.phone) return kPhone;
        return w.kind == kSnow || w.kind == kRain ? kFalling : kDry;
    }
    void follow(int speed, bool park, uint32_t ms) {
        if (park) { driving_ = false; slow_ = false; return; }
        if (speed < 0 || speed > kDrivingFrom) { driving_ = true; slow_ = false; return; }         // not known: as if driving
        if (speed > kStandingFrom) { slow_ = false; return; }                                      // between the two: as it was
        if (!slow_) { slow_ = true; slowMs_ = ms; }
        if (ms - slowMs_ >= (uint32_t)kStandingMs) driving_ = false;
    }
    bool driving_, slow_;
    uint32_t slowMs_;
    bool clear_;
    uint32_t clearMs_;
    State last_;
};
}  // namespace sky
#endif
