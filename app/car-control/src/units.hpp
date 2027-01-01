// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Which control unit is which, and the only questions and commands this project may ever send to one (mayAsk).
// The index numbers are those of BMW's own assignment table (22 F150); the forms and scales of the commands are those of BMW's descriptions
// of the same units. docs: README.md, "What is sent".
#ifndef CAR_CONTROL_UNITS_HPP
#define CAR_CONTROL_UNITS_HPP
#include <stddef.h>
#include <stdint.h>
#include <vector>

namespace control {
typedef std::vector<uint8_t> Bytes;
enum Unit { kEngineUnit = 0x12, kEngineUnit2 = 0x13, kGearbox = 0x18, kTransferCase = 0x19, kBrakes = 0x29 };

// The menu entry shows a text for each family: keep the order the same as in make_control_pages.py.
enum Family { kUnknownEngine, kN52, kN54, kN55, kN20, kN13, kS55, kN63, kS63, kN74, kB48, kDde7, kDde8, kFamilies };
// How the exhaust flap is moved.
//   kFlapPercent   2F 60FD 03 <% x 100>                        DME 8 (B38, B48, B58)
//   kFlapS55       2F 60FD 03 <% x 655.36> <s / 2> FF          S55: electric only
//   kFlapBoth      the same, and for a vacuum flap 2F 60C1 03 FF <0/1> <s / 2> FF       N20, N55, N63, S63
//   kFlapOld       2F 60C1 03 FF <0/1> <s / 2>                 the first N55, N54, N63, N74
enum FlapKind { kNoFlap, kFlapPercent, kFlapS55, kFlapBoth, kFlapOld };

struct Engine {
    uint32_t index;
    uint8_t family, flap;
    bool second;                 // a second engine unit (13) with a flap of its own
    uint16_t rpmId, speedId;     // engine speed and road speed for a unit that does not answer the general questions 01 0C and 01 0D
    uint16_t rpmPer, speedPer;   // rpm = raw / rpmPer; km/h = raw / speedPer
};
inline const Engine* engineOf(uint32_t index) {
    static const Engine k[] = {
        {0x0F13E0, kN52, kNoFlap, false, 0, 0, 1, 1},
        {0x0F1370, kN54, kFlapOld, false, 0, 0, 1, 1},
        {0x0F1090, kN63, kFlapOld, false, 0, 0, 1, 1},
        {0x0F1380, kN74, kFlapOld, true, 0, 0, 1, 1},
        {0x0F13F0, kN55, kFlapOld, false, 0x4807, 0x4AB1, 4, 128},
        {0x0F1910, kN55, kFlapBoth, false, 0x4807, 0x4AB1, 4, 128},
        {0x0F2220, kN55, kFlapBoth, false, 0x4807, 0x4AB1, 4, 128},
        {0x0F1810, kN20, kFlapBoth, false, 0x4807, 0x4AB1, 4, 128},
        {0x0F17F0, kN13, kNoFlap, false, 0x4807, 0, 4, 1},
        {0x0F1EA0, kS55, kFlapS55, false, 0x4807, 0x4AB1, 4, 128},
        {0x0F1A20, kN63, kFlapBoth, true, 0, 0, 1, 1},
        {0x0F1A10, kS63, kFlapBoth, true, 0, 0, 1, 1},
        {0x0F1D20, kB48, kFlapPercent, false, 0x4807, 0x4AB1, 4, 128},
        {0x0F1D22, kB48, kFlapPercent, false, 0x4807, 0x4AB1, 4, 128},
        {0x0F1D26, kB48, kFlapPercent, false, 0x4807, 0x4AB1, 4, 128},
        {0x0F2424, kB48, kFlapPercent, false, 0x4807, 0x4AB1, 2, 100},
        {0x0F2428, kB48, kFlapPercent, false, 0x4807, 0x4AB1, 2, 100},
        {0x0F2429, kB48, kFlapPercent, false, 0x4807, 0x4AB1, 2, 100},
        {0x0F25A0, kB48, kFlapPercent, false, 0x4807, 0x4AB1, 2, 100},
        {0x0F25A2, kB48, kFlapPercent, false, 0x4807, 0x4AB1, 2, 100},
        {0x0F10A0, kDde7, kNoFlap, false, 0, 0, 1, 1},
        {0x0F1740, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F18A0, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F1920, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F17B0, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F17B4, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F17B8, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F17BC, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F1EF0, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F1F70, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F1F80, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F1F90, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F1FA0, kDde7, kNoFlap, false, 0x5955, 0x4C14, 2, 218},
        {0x0F1FE8, kDde8, kNoFlap, false, 0, 0, 1, 1},
        {0x0F1FF0, kDde8, kNoFlap, false, 0, 0, 1, 1},
        {0x0F1FF4, kDde8, kNoFlap, false, 0, 0, 1, 1},
        {0x0F1FF8, kDde8, kNoFlap, false, 0, 0, 1, 1}};
    for (size_t i = 0; i < sizeof k / sizeof *k; ++i)
        if (k[i].index == index) return &k[i];
    return NULL;
}
inline bool isDiesel(int family) { return family == kDde7 || family == kDde8; }
// Petrol engines whose unit tells the values of the pages Turbo, Injection and Battery, all under the same numbers. Not the older ones: N52, N54, N74 and the first N63.
inline bool tellsPetrol(uint32_t index) {
    const Engine* e = engineOf(index);
    return e && !isDiesel(e->family) && (e->rpmId == 0x4807 || index == 0x0F1A20 || index == 0x0F1A10);
}
// What the filter's 44BB tells: 4 to 6, a burn-off is asked for, by the unit itself or by a tester.
inline bool isAskedFor(unsigned v) { return v >= 4 && v < 7; }
inline bool isFirstN55(uint32_t index) { return index == 0x0F13F0; }
// The newer half of the DME 8: the one that counts engine speed in halves.
inline bool isLateDme8(uint32_t index) {
    const Engine* e = engineOf(index);
    return e && e->family == kB48 && e->rpmPer == 2;
}
// The older half of the DDE 7: they give the boost pressure in smaller steps than the others.
inline bool isEarlyDde7(uint32_t i) {
    static const uint32_t k[] = {0x0F10A0, 0x0F1740, 0x0F18A0, 0x0F1920, 0x0F17B0, 0x0F17B4, 0x0F17B8, 0x0F17BC, 0x0F1EF0};
    for (size_t n = 0; n < sizeof k / sizeof *k; ++n)
        if (k[n] == i) return true;
    return false;
}

template <size_t N>
bool oneOf(uint32_t index, const uint32_t (&list)[N]) {
    for (size_t i = 0; i < N; ++i)
        if (list[i] == index) return true;
    return false;
}
// xDrive of the cars with the engine lengthwise: one transfer case, and the brake and gearbox units it is built with.
inline bool knownBrakes(uint32_t i) {
    static const uint32_t k[] = {0x0F1060, 0x0F1620, 0x0F1860, 0x0F18F0, 0x0F1F30, 0x0F1BD0};
    return oneOf(i, k);
}
inline bool knownCase(uint32_t i) { return i == 0x0F1480; }
inline bool knownGearbox(uint32_t i) {
    static const uint32_t k[] = {0x0F1270, 0x0F14B0, 0x0F14B8, 0x0F1890, 0x0F1F20};
    return oneOf(i, k);
}

// ---- BM3: where its marker and, for each ROM it is known for, its map switch are ----
const uint32_t kBm3Marker = 0x807FFE50u;
const unsigned kBm3MarkerSize = 255;
inline uint32_t bm3Switch(const char* rom) {           // 9 characters; 0: not known
    static const char* const early[] = {"F4C900001", "F4C9G5700", "F4C9G5701", "F4C9G5702", "F4C9G5704", "F4C9G5900", "F4C9G5901", "F4C9G5902",
        "F4C9G5904", "F4C9G5F00", "F4C9G5F01", "F4C9G5F02", "F4C9G5F04", "F4C9G5H00", "F4C9G5H01", "F4C9G5H02", "F4C9G5H04", "F4C9L8A00",
        "F4C9L8A01", "F4C9L8A02", "F4C9L8A04", "F4C9L8C00", "F4C9L8C01", "F4C9L8C02", "F4C9L8C04", "F4C9L8E00", "F4C9L8E01", "F4C9L8E02",
        "F4C9L8E04", "F4C9L8G00", "F4C9L8G01", "F4C9L8G02", "F4C9L8G03", "F4C9L8G04", "F4C9L8G06", "F4C9L8J00", "F4C9L8J01", "F4C9L8J02",
        "F4C9L8J04", "F4C9L8N01", "F4C9L8N02", "F4C9L8N04", "F4C9L8R02", "F4C9L8R03", "F4C9L8R04", "F4C9L8R05"};
    static const char* const late[] = {"F4C9G5705", "F4C9G5905", "F4C9G5F05", "F4C9G5H05", "F4C9L8A05", "F4C9L8C05", "F4C9L8E05", "F4C9L8G05",
        "F4C9L8J05", "F4C9L8N05", "F4C9L8R06", "F4C9L8R07", "F4C9L8Y04", "F4C9L8Y05"};
    for (size_t i = 0; i < sizeof early / sizeof *early; ++i)
        if (!memcmp(early[i], rom, 9)) return 0x60038006u;
    for (size_t i = 0; i < sizeof late / sizeof *late; ++i)
        if (!memcmp(late[i], rom, 9)) return 0x50038006u;
    return 0;
}
// The ROM in the marker: "BM3_", then exactly one '#', then the ROM (9) and the build (5), then the end or '_'.
inline bool bm3Rom(const uint8_t* p, size_t n, char rom[10]) {
    if (n != kBm3MarkerSize || memcmp(p, "BM3_", 4)) return false;
    size_t at = 0;
    for (size_t i = 4; i < n; ++i)
        if (p[i] == '#') { if (at) return false; at = i + 1; }
    if (!at || at + 15 > n) return false;
    for (size_t i = 0; i < 14; ++i) {
        const uint8_t c = p[at + i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
    }
    if (p[at + 14] != 0 && p[at + 14] != '_') return false;
    memcpy(rom, p + at, 9);
    rom[9] = 0;
    return true;
}

// ---- the gate: whatever goes wrong elsewhere, nothing but this leaves the program ----
inline bool isCommand(const Bytes& q) {      // it changes something in the car
    if (q.empty()) return true;
    return !(q[0] == 0x22 || q[0] == 0x01 || q[0] == 0x23 || q[0] == 0x2C);      // 2C: a reading list, in RAM, of the asker
}
// Asks a diesel for a burn-off, as BMW's own workshop function does: in the unit's record of the particulate filter (5FB4) the fuel used since the last one becomes 200.00 l,
// far more than the unit waits for. The DDE 7 takes a form of 100 bytes: case 06 (one value), value 05 (this one), its place; all else is zero and stays as it is in the
// unit. The DDE 8 takes its whole record back as it was read, with this value changed and four unused bytes zero.
enum { kBurnFuel = 20000, kBurnSize7 = 100, kBurnAt7 = 48, kBurnLeast8 = 74, kBurnMost8 = 200, kBurnAt8 = 46, kBurnCount8 = 48, kBurnUnused8 = 66 };
inline bool isBurnOff(const Bytes& q) {
    if (q.size() < kBurnLeast8 || q.size() > kBurnMost8 || q[0] != 0x2E || q[1] != 0x5F || q[2] != 0xB4) return false;
    const uint8_t high = kBurnFuel >> 8, low = kBurnFuel & 0xFF;
    if (q.size() == kBurnSize7 && q[3] == 4 && q[4] == 6 && q[5] == 5) {
        for (size_t i = 6; i < kBurnSize7; ++i)
            if (q[i] != (i == kBurnAt7 ? high : i == kBurnAt7 + 1 ? low : 0)) return false;
        return true;
    }
    for (int i = 0; i < 4; ++i)
        if (q[kBurnUnused8 + i]) return false;
    return q[kBurnAt8] == high && q[kBurnAt8 + 1] == low;
}
// It only gives the exhaust flap back to the car.
inline bool isGiveBack(const Bytes& q) {
    return q.size() >= 3 && q[0] == 0x2F && ((q.size() == 4 && q[1] == 0x60 && q[3] == 0) || (q.size() == 3 && q[1] == 2 && q[2] == 0));
}
inline bool mayAsk(uint8_t unit, const Bytes& q) {
    const size_t n = q.size();
    if (n < 2) return false;
    const unsigned id = n > 2 ? (unsigned)(q[1] << 8 | q[2]) : 0;
    const bool engine = unit == kEngineUnit || unit == kEngineUnit2;
    if (!engine && unit != kGearbox && unit != kTransferCase && unit != kBrakes) return false;
    switch (q[0]) {
        case 0x22: return n == 3 && (id >> 8) != 0xF1 ? true : n == 3 && id == 0xF150;      // of the identification only the index: no VIN
        case 0x01: return unit == kEngineUnit && n == 2 && (q[1] == 0x0C || q[1] == 0x0D);
        case 0x2C: {
            if (unit != kEngineUnit || n < 4) return false;
            const unsigned list = q[2] << 8 | q[3];
            if (q[1] == 0x03) return n == 4 && (list == 0xF301 || list == 0xF303);
            if (q[1] == 0x01) return n == 8 && list == 0xF303 && q[6] == 1 && q[7] >= 1 && q[7] <= 4;
            return q[1] == 0x02 && n == 11 && list == 0xF301 && q[4] == 0x24 && q[5] == 0x80 && q[6] == 0x7F && q[7] == 0xFE && q[8] == 0x50 &&
                   q[9] == 0 && q[10] == kBm3MarkerSize;
        }
        case 0x23: {
            if (unit != kEngineUnit || n != 7 || q[1] != 0x14) return false;
            const uint32_t a = (uint32_t)q[2] << 24 | q[3] << 16 | q[4] << 8 | q[5];
            return (a >= kBm3Marker && a + q[6] <= kBm3Marker + kBm3MarkerSize) || ((a == 0x60038006u || a == 0x50038006u) && q[6] == 1);
        }
        case 0x3E: {           // BM3's own way to write one of its places: the map switch, two bytes, nothing else
            if (unit != kEngineUnit || n != 9 || q[1] != 0x14 || q[6] != 2 || q[7] > 3 || q[8] != 1) return false;
            const uint32_t a = (uint32_t)q[2] << 24 | q[3] << 16 | q[4] << 8 | q[5];
            return a == 0x60038006u || a == 0x50038006u;
        }
        case 0x2E:
            if (unit == kBrakes) return n == 4 && id == 0xDBE1 && q[3] <= 1;
            if (unit != kEngineUnit) return false;
            if (id == 0x5FFD) return n == 4 && q[3] <= 1;
            if (id == 0x5FB4) return isBurnOff(q);
            return n == 5 && ((id == 0x6945 && q[3] <= 4) || (id == 0x6946 && q[3] <= 5) || (id == 0x6947 && q[3] <= 1)) &&
                   q[4] == (uint8_t)(q[1] + q[2] + q[3]);
        case 0x2F: {
            if (!engine) return false;
            if (n == 3) return unit == kEngineUnit && ((q[1] == 1 && q[2] <= 3) || (q[1] == 2 && q[2] <= 2) || (q[1] == 3 && q[2] <= 1));      // MHD
            if (n == 4) return (id == 0x60FD || id == 0x60C1) && q[3] == 0;
            if (q[3] != 3) return false;
            if (id == 0x60C1) return (n == 7 || (n == 8 && q[7] == 0xFF)) && q[4] == 0xFF && q[5] <= 1 && q[6] == 10;
            if (id != 0x60FD) return false;
            const unsigned raw = n >= 6 ? q[4] << 8 | q[5] : 0;
            if (n == 6) return raw == 1000 || raw == 9000;
            return n == 8 && (raw == 6554 || raw == 58982) && q[6] == 10 && q[7] == 0xFF;
        }
    }
    return false;
}
}  // namespace control
#endif
