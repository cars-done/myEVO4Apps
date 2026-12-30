// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef CAR_GEAR_HPP
#define CAR_GEAR_HPP

// The car's gear, for the reversing camera: MOST FBlock 0x05 inst 00 fkt 0x228, Status, byte 0: 1 N, 2 R, 3 P, 4 and up
// driving (5 and up follow the forward gear in an automatic), 0 and 15 say nothing. Nothing is sent before the first shift.
// The firmware's speed lock reads this function, 1 as N and 3 as P. Only listened to.

#include "most/client.hpp"

#include <stdint.h>
#include <stdio.h>

namespace nbt {
namespace car {

const uint8_t kGearFBlock = 0x05, kGearInst = 0x00;
const uint16_t kGearFkt = 0x228;
enum { kGearNeutral = 1, kGearReverse = 2, kGearPark = 3, kGearDriveFirst = 4, kGearDriveLast = 14 };

// N, R, P or, for every forward gear, kGearDriveFirst; -1 for a raw value that says nothing.
inline int gearFromRaw(int raw) {
    if (raw >= kGearNeutral && raw <= kGearPark) return raw;
    if (raw >= kGearDriveFirst && raw <= kGearDriveLast) return kGearDriveFirst;
    return -1;
}

inline const char* gearName(int gear) {
    return gear == kGearNeutral ? "NEUTRAL" : gear == kGearReverse ? "REVERSE" : gear == kGearPark ? "PARK" : "DRIVE";
}

// The car reports a gear only when the selector moves. With the car in reverse before nbt-aad starts, or while its MOST
// connection was away, there is no report at all. iDrive knows the gear from its own start on: the menu entry hands it over
// as "gear <n>", with the same numbers (seen in the logs of three cars, 2026-12). -1: such a text says nothing.
inline int gearFromText(const char* text) {
    int raw = -1;
    return text && sscanf(text, "gear %d", &raw) == 1 ? gearFromRaw(raw) : -1;
}
// The gear to go by: the car's own report, and iDrive's word until there is one.
inline int gearKnown(int car, int idrive) { return car >= 0 ? car : idrive; }

typedef void (*CarGearCb)(int gear, void* user);

// A consumer of the MOST client. It hands on every report that says something, also the same gear again: after a lost
// MOST connection the main loop has forgotten the gear. A silent or invalid signal hands on nothing. The callback runs on
// the DSI callback thread: see the handler rules in most/client.hpp.
class CarGear {
public:
    CarGear() : last_(-1), badLengthLogged_(false), cb_(NULL), user_(NULL) {}

    // Before the client's start(). False: the client has no room for the route.
    bool attach(most::Client& client, CarGearCb cb, void* user) {
        cb_ = cb;
        user_ = user;
        return client.addRoute(kGearFBlock, kGearInst, kGearFkt, most::kOpStatus, &CarGear::tramp, this);
    }

private:
    static void tramp(const most::View& m, void* self) { static_cast<CarGear*>(self)->onGear(m); }
    void onGear(const most::View& m) {
        if (m.len != 1 || !m.data) {
            if (!badLengthLogged_) printf("[Gear] payload of %u bytes on fkt %03X, expected 1\n", (unsigned)m.len, kGearFkt);
            badLengthLogged_ = true;
            return;
        }
        const int gear = gearFromRaw(m.data[0]);
        if (gear < 0) return;
        if (gear != last_) printf("[Gear] %s (raw %u)\n", gearName(gear), (unsigned)m.data[0]);
        last_ = gear;
        if (cb_) cb_(gear, user_);
    }

    int last_;               // for the log
    bool badLengthLogged_;
    CarGearCb cb_;
    void* user_;
};

} // namespace car
} // namespace nbt

#endif
