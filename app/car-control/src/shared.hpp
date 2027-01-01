// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// What the menu entry (nbt_car_control_app.cpp) and the program (nbt-car-control) tell each other: two small files in RAM, one line each.
// kWantFile: the page that is shown and the last press. kStatusFile: everything the pages show. A line that was read while it was being
// written does not add up and is left out.
#ifndef CAR_CONTROL_SHARED_HPP
#define CAR_CONTROL_SHARED_HPP
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace control {

#ifndef CAR_CONTROL_RAM
#define CAR_CONTROL_RAM "/dev/shmem/"
#endif
static const char kWantFile[] = CAR_CONTROL_RAM "nbt-car-control-want";
static const char kStatusFile[] = CAR_CONTROL_RAM "nbt-car-control-status";
enum { kFreshMs = 3000 };                 // older: the other side is gone. A press is never carried out later than this.

enum Page { kPageNone, kPageMain, kPageFlap, kPageDrive, kPageTune, kPageFilter, kPageTurbo, kPageInjection, kPageBattery, kPageGearbox, kPageTest };
enum Command { kNothing, kTest, kFlapAuto, kFlapOpen, kFlapClose, kAllWheels, kRearWheels, kMap, kBurbles, kCooling, kSound, kBurnOff };
enum Tune { kNoTune, kMhd, kBm3, kMgFlasher, kTunes };
enum FlapType { kVacuum, kElectric, kFlapTypes };

// Why something is as it is; also the answer to a press.
enum Why { kFine, kWorking, kDone, kNoConnection, kTestFirst, kNotThisCar, kNoAnswer, kRefused, kNotNow, kNotConfirmed, kMoving, kNotInPark,
           kEngineOff, kEngineFast, kCaseWorn, kCaseBusy, kStateUnknown, kAlready, kPaused, kWrongRom, kLocked, kWhys };
enum Way { kConnecting, kByMost, kByEthernet, kNoWay };
enum Step { kNotTried, kStepOk, kStepSilent, kStepWrong };         // one line of the connection test
enum TestState { kNoTest, kTesting, kPassed, kFailed };
enum FlapState { kCarDecides, kHeldOpen, kHeldClosed };
enum DriveState { kDriveUnknown, kDriveAll, kDriveRear, kDriveFallback, kDriveAsleep };
enum ClutchState { kClutchOpen, kClutchSlips, kClutchLocked };      // the converter's clutch in an automatic gearbox
enum FilterState { kFilterUnknown, kFilterNormal, kFilterBurning, kFilterDone, kFilterInterrupted, kFilterBlocked, kFilterAskedFor };

enum Field {
    sWay, sEngine, sIndex, sPassed, sTest, sStepEngine, sStepRepeat, sStepRefusal, sStepSpeed, sStepBrakes, sStepCase, sStepGearbox,
    sFlapKind, sFlap, sFlapWhy, sDrive, sDriveWhy, sMap, sBurbles, sCooling, sSound, sTuneWhy, sBurnWhy,
    sFilter, sSoot10, sExhaust, sPressure, sSinceKm, sAverageKm, sCount,
    // the other values; a number at the end: times ten or a hundred. Pressures in mbar above the air outside. Diesels tell the turbo's speed, petrol engines how far the boost control is driven, in percent
    sBoost, sBoostWant, sTurboRpm, sBoostDrive10, sAirMass, sIntake, sCooled, sRail, sRailWant, sQuantity10, sFuelTemp, sCylinder100, sCylinderLast = sCylinder100 + 5,
    sLambda100, sLambdaWant100, sMix100, sMixLearned100,          // petrol: the mixture and what is corrected, in percent
    sVolt10, sAmpere10, sBatteryTemp, sOutsideTemp, sLoad, sAlternator, sGearboxOil, sClutch,
    sDone, sCode, kFields
};
const int kUnknown = -100000;

struct Status {
    uint32_t ms;
    int v[kFields];
    Status() : ms(0) {
        for (int i = 0; i < kFields; ++i) v[i] = 0;
        v[sMap] = v[sBurbles] = v[sCooling] = v[sSound] = kUnknown;
        for (int i = sSoot10; i <= sClutch; ++i) v[i] = kUnknown;
    }
};
struct Want {
    uint32_t ms, pressMs;                    // pressMs: when seq was pressed
    int page, seq, command, value, flapType, tune;
    Want() : ms(0), pressMs(0), page(kPageNone), seq(0), command(kNothing), value(0), flapType(kVacuum), tune(kNoTune) {}
};

inline unsigned sumOf(const char* s, size_t n) {
    unsigned a = 1, b = 0;
    for (size_t i = 0; i < n; ++i) { a = (a + (unsigned char)s[i]) % 65521; b = (b + a) % 65521; }
    return b << 16 | a;
}
inline bool putLine(const char* path, const uint32_t ms, const int* v, int n) {
    char s[1000];
    int len = snprintf(s, sizeof s, "nbtcc1 %u", (unsigned)ms);
    for (int i = 0; i < n; ++i) len += snprintf(s + len, sizeof s - len, " %d", v[i]);
    len += snprintf(s + len, sizeof s - len, " %u\n", sumOf(s, len));
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    const bool ok = write(fd, s, len) == len;
    close(fd);
    return ok;
}
inline bool getLine(const char* path, uint32_t& ms, int* v, int n) {
    char s[1020];
    const int fd = open(path, O_RDONLY);
    if (fd < 0) return false;
    const int len = (int)read(fd, s, sizeof s - 1);
    close(fd);
    if (len < 10) return false;
    s[len] = 0;
    if (strncmp(s, "nbtcc1 ", 7) || s[len - 1] != '\n') return false;
    const char* last = strrchr(s, ' ');
    if (strtoul(last, NULL, 10) != sumOf(s, last - s)) return false;
    char* p = s + 7;
    ms = (uint32_t)strtoul(p, &p, 10);
    for (int i = 0; i < n; ++i) {
        if (p >= last) return false;
        v[i] = (int)strtol(p, &p, 10);
    }
    return p == last;
}
inline bool put(const Status& s) { return putLine(kStatusFile, s.ms, s.v, kFields); }
inline bool get(Status& s) { Status t; if (!getLine(kStatusFile, t.ms, t.v, kFields)) return false; s = t; return true; }
inline bool put(const Want& w) {
    const int v[7] = {w.page, w.seq, w.command, w.value, w.flapType, w.tune, (int)w.pressMs};
    return putLine(kWantFile, w.ms, v, 7);
}
inline bool get(Want& w) {
    int v[7];
    uint32_t ms;
    if (!getLine(kWantFile, ms, v, 7)) return false;
    w.ms = ms; w.page = v[0]; w.seq = v[1]; w.command = v[2]; w.value = v[3]; w.flapType = v[4]; w.tune = v[5]; w.pressMs = (uint32_t)v[6];
    return true;
}
inline bool fresh(uint32_t then, uint32_t now) { return (uint32_t)(now - then) < (uint32_t)kFreshMs; }
}  // namespace control
#endif
