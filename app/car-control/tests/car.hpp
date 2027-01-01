// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// A pretend car for the tests: answers as the control units do, and checks every message it is sent.
#pragma once
#include <map>
#include <string>
#include "../src/control.hpp"
using namespace control;

static int g_failed = 0, g_checks = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_failed; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

static Bytes hex(const char* s) {
    Bytes b;
    unsigned v;
    int n;
    while (sscanf(s, " %2x%n", &v, &n) == 1) { b.push_back((uint8_t)v); s += n; }
    return b;
}
static std::string text(uint8_t unit, const Bytes& q) {
    char s[8];
    snprintf(s, sizeof s, "%02X:", unit);
    std::string t = s;
    for (size_t i = 0; i < q.size(); ++i) { snprintf(s, sizeof s, "%02X", q[i]); t += s; }
    return t;
}

struct Car : Link, World {
    int lines;                                             // written into the log
    uint32_t t, index;
    int owed;                                            // the file flap.back
    int secondNotNow;                                    // the second engine unit says "not now": 1 gives the flap back, 2 does not do that either
    int turns, kmh, wayNow, silentAfter, nrc;            // nrc: answer to every command; silentAfter: questions until nobody answers
    bool general, plain, writesWork, saved, obeyDrive, loseWriteAnswer;
    uint32_t savedIndex;
    int savedWay, awd, qualifier, caseState, caseFlags, park, wrongEcho;
    std::map<unsigned, Bytes> did, gear;                 // the engine's values, the gearbox's
    std::map<unsigned, int> refuses;                     // this unit, or the gateway for it, refuses everything with this code
    std::map<unsigned, uint32_t> others;                 // index of the other units
    std::vector<std::string> commands;
    Bytes marker;
    std::vector<unsigned> list;                          // the reading list: its values' numbers
    size_t listMost;                                     // so many values fit into it
    bool listKeepsLast;                                  // a new value takes the place of the others
    int bm3Map, lists, asked;                            // lists: questions about reading lists
    int busy, laters;                                    // busy: so many questions to the engine are answered with "not now"; laters: how often the value later was
    unsigned later;                                      // this value always
    uint32_t bm3At;
    Status last;
    explicit Car(uint32_t i) : lines(0), t(1000), index(i), owed(kCarDecides), secondNotNow(0), turns(800), kmh(0), wayNow(kByMost), silentAfter(-1), nrc(0), general(true), plain(true),
        writesWork(true), saved(false), obeyDrive(true), loseWriteAnswer(false), savedIndex(0), savedWay(0), awd(1), qualifier(0x20), caseState(2),
        caseFlags(0), park(1), wrongEcho(0), listMost(99), listKeepsLast(false), bm3Map(-1), lists(0), asked(0), busy(0), laters(0), later(0), bm3At(0) {}
    uint32_t now() { return t; }
    void sleep(unsigned ms) { t += ms; }
    void publish(const Status& s) { last = s; }
    void log(const char*) { ++lines; }
    bool passedLoad(uint32_t& i, int& w) { i = savedIndex; w = savedWay; return saved; }
    void passedSave(uint32_t i, int w) { saved = true; savedIndex = i; savedWay = w; }
    void passedForget() { saved = false; }
    int flapOwed() { return owed; }
    void flapOwe(int state) { owed = state; }
    int way() { return wayNow; }
    Reply no(int code) { return Reply(Reply::kRefusal, code); }
    Reply yes(const Bytes& b) { Reply r(Reply::kOk); r.d = b; return r; }
    Reply value(unsigned id, const Bytes& v) {
        Bytes b;
        b.push_back(0x62); b.push_back(id >> 8); b.push_back(id & 0xFF);
        b.insert(b.end(), v.begin(), v.end());
        return yes(b);
    }
    Reply indexOf(uint32_t i) { Bytes v; v.push_back(i >> 16); v.push_back(i >> 8); v.push_back(i); return value(0xF150, v); }
    Reply ask(uint8_t unit, const Bytes& q, unsigned) {
        if (unit == kEngineUnit && busy > 0) { --busy; ++asked; t += 40; return no(0x22); }
        if (unit == kEngineUnit && later && q.size() > 2 && (unsigned)(q[1] << 8 | q[2]) == later) { ++asked; ++laters; t += 40; return no(0x22); }
        CHECK(mayAsk(unit, q));
        ++asked;
        t += 40;
        if (wayNow != kByMost && wayNow != kByEthernet) return Reply(Reply::kNotSent);
        const bool command = isCommand(q);
        if (command) {
            CHECK(saved || isGiveBack(q));               // nothing before the test has passed
            commands.push_back(text(unit, q));
        }
        if (silentAfter == 0) { t += 1000; return Reply(); }
        if (silentAfter > 0) --silentAfter;
        const unsigned id = q.size() > 2 ? q[1] << 8 | q[2] : 0;
        if (command && nrc && !(unit == kEngineUnit2 && secondNotNow)) return no(nrc);
        if (refuses.count(unit)) return no(refuses[unit]);
        if (unit != kEngineUnit) {
            if (!others.count(unit)) { t += 1000; return Reply(); }
            if (id == 0xF150) return indexOf(others[unit]);
            if (unit == kBrakes && q[0] == 0x22 && id == 0xDBE1) return value(id, Bytes(1, awd));
            if (unit == kBrakes && q[0] == 0x2E) {
                CHECK(turns >= 400 && turns <= 2000 && kmh == 0 && park == 1);
                if (obeyDrive) { awd = q[3]; qualifier = awd ? 0x20 : 0x28; }
                if (loseWriteAnswer) return Reply();
                return yes(hex("6E DB E1"));
            }
            if (unit == kTransferCase && id == 0x4002) { Bytes v(4, 0); v[2] = qualifier; return value(id, v); }
            if (unit == kTransferCase && id == 0x4004) { Bytes v(2, 0); v[0] = caseState; v[1] = caseFlags; return value(id, v); }
            if (unit == kGearbox && gear.count(id)) return value(id, gear[id]);
            if (unit == kGearbox && id == 0xDA27) { Bytes v(6, 0); v[1] = park; return value(id, v); }
            if (unit == kEngineUnit2 && q[0] == 0x2F && (secondNotNow == 2 || (secondNotNow && !isGiveBack(q)))) return no(0x22);
            if (unit == kEngineUnit2 && q[0] == 0x2F) { Bytes b(q.begin(), q.begin() + 4); b[0] = 0x6F; return yes(b); }
            return no(0x31);
        }
        if (q[0] == 0x01) {
            if (!general) return no(0x11);
            Bytes b = hex("41 00");
            b[1] = q[1];
            if (q[1] == 0x0C) { b.push_back(turns * 4 >> 8); b.push_back(turns * 4); } else b.push_back(kmh);
            return yes(b);
        }
        if (q[0] == 0x22) {
            if (id == 0xF150) return wrongEcho && !--wrongEcho ? indexOf(0x0F0001) : indexOf(index);
            if (id == 0xF303 || id == 0xF301) {
                Bytes b;
                for (size_t i = 0; i < list.size(); ++i) b.insert(b.end(), did[list[i]].begin(), did[list[i]].end());
                return b.empty() ? no(0x31) : value(id, b);
            }
            return plain && did.count(id) ? value(id, did[id]) : no(0x31);
        }
        if (q[0] == 0x2C) {
            ++lists;
            if (q[1] == 3) { const bool had = !list.empty(); list.clear(); return had ? yes(hex("6C 03 F3 03")) : no(0x31); }
            if (q[1] == 2) return no(0x31);
            const unsigned d = q[4] << 8 | q[5];
            if (!did.count(d) || did[d].size() != q[7]) return no(0x31);
            if (list.size() >= listMost) return no(0x31);
            for (size_t i = 0; i < list.size(); ++i) CHECK(list[i] != d);
            if (listKeepsLast) list.clear();
            list.push_back(d);
            return yes(hex("6C 01 F3 03"));
        }
        const uint32_t a = q.size() >= 7 ? (uint32_t)q[2] << 24 | q[3] << 16 | q[4] << 8 | q[5] : 0;
        if (q[0] == 0x23) {
            Bytes b(1, 0x63);
            if (a >= kBm3Marker) { if (marker.empty()) return no(0x31); b.insert(b.end(), marker.begin() + (a - kBm3Marker), marker.begin() + (a - kBm3Marker) + q[6]); }
            else if (a == bm3At && bm3Map >= 0) b.push_back(bm3Map);
            else return no(0x31);
            return yes(b);
        }
        if (q[0] == 0x3E) {
            CHECK(a == bm3At && kmh == 0);
            if (writesWork) bm3Map = q[7];
            return yes(hex("7E 3D"));
        }
        if (q[0] == 0x2E) {
            if (id == 0x5FFD && writesWork) did[id] = Bytes(1, q[3]);
            if (id == 0x5FB4) {
                CHECK(kmh == 0 && q.size() == (isNew() ? did[id].size() + 3 : 100));
                if (writesWork) { did[0x44BC] = hex("4E 20"); did[0x44BB] = hex("04"); }
                if (loseWriteAnswer) { t += 1000; return Reply(); }
            }
            Bytes b(q.begin(), q.begin() + 3); b[0] = 0x6E; return yes(b);
        }
        Bytes b(q.begin(), q.begin() + (q.size() < 4 ? q.size() : 4)); b[0] = 0x6F; return yes(b);
    }
    bool isNew() const { return engineOf(index) && engineOf(index)->family == kDde8; }
    int count(const char* c) const { int n = 0; for (size_t i = 0; i < commands.size(); ++i) n += commands[i] == c; return n; }
};
static Bytes be16(double raw) { const int v = (int)(raw + .5); Bytes b(1, v >> 8); b.push_back(v & 0xFF); return b; }
// The values of the pages turbo, injection, battery and gearbox, as BMW's description of that unit writes them
static void engineValues(Car& c, uint32_t index, bool six = false) {
    const bool newest = index >= 0x0F1FE8, early = isEarlyDde7(index);
    c.did[0x4CF0] = be16(1000 / .03051804); c.did[0x4841] = be16(2250 / (early ? .09155413 : .15259022)); c.did[0x42C8] = be16(2300 / .09155413);
    c.did[0x4D67] = be16(40000); c.did[0x47DC] = be16(4120); c.did[0x4846] = be16((24 + 273.14) * 10); c.did[0x4843] = be16(14100);
    c.did[0x4748] = be16(812 / .04577707); c.did[0x4715] = be16(820 / .04577707); c.did[0x4459] = be16((47 + 50) * 100); c.did[0x50A6] = be16((-8 + 273.14) * 10);
    const double cylinders[] = {.25, -.12, 0, -1.4, six ? .5 : 0, six ? -.5 : 0};
    for (int i = -1; i < 6; ++i) {
        const double x = i < 0 ? 18.4 : cylinders[i];
        c.did[i < 0 ? 0x45D4 : 0x5570 + i] = newest ? be16((x + 327.67) * 100) : be16((x + 100) * 65535 / 200);
    }
    c.did[0x428D] = be16((14.3 - 6) / .00025); c.did[0x4286] = be16((12.5 + 200) / .08); c.did[0x428C] = be16((19 + 50) / .00923705);
    c.did[0x4290] = hex("2E"); c.did[0x425A] = be16(38 / .0030518); c.did[0x46F0] = hex("7C");
}
// The pages of a petrol engine
static void petrolValues(Car& c) {
    const bool late = c.index >= 0x0F2424, first = c.index == 0x0F13F0;
    c.did[0x4201] = be16(1000 * 25.6); c.did[0x4205] = be16(1820 * 12.8); c.did[0x4AB0] = be16(1850 * 25.6); c.did[0x4AAB] = be16(.452 * 65536);      // hPa; boost .82, target .85 bar
    c.did[0x4ABC] = be16(3180); c.did[0x580F] = hex("60"); if (!first) c.did[0x59D4] = be16((38 + 273.15) / .0234375);                                  // 24 and 38 degrees
    c.did[0x5853] = be16(14300); c.did[0x5852] = be16((12.5 + 200) / .02); c.did[0x5854] = hex("5C");                                                   // 21 degrees
    if (late) c.did[0x5817] = be16((-9 + 273.14) * 10); else c.did[0x5817] = hex("34");                                                                  // -9 degrees
    if (first) { c.did[0x4604] = hex("2E"); c.did[0x5887] = hex("80"); } else { c.did[0x4604] = be16(46 * 8); c.did[0x5887] = be16(50 / .005); }
    if (!first) c.did[0x4650] = hex("B0");                                                                                                              // 84 degrees
    c.did[0x58EF] = be16(198.4 / .005); c.did[0x5837] = be16(200 / .005); c.did[0x4522] = be16(21.3 / .02119478); c.did[0x4AD5] = hex("7C");      // 45 degrees
    c.did[0x5889] = be16(.99 * 4096); c.did[0x5816] = be16(4096); c.did[0x5806] = be16(1.0325 * 32768); c.did[0x4A85] = be16(.985 * 32768);
}
static void gearboxValues(Car& c, int oil, int clutch) {   // an automatic one that tells its own
    c.others[kGearbox] = 0x0F14B8; c.gear[0xDA12] = be16(oil + 48); c.gear[0xDA22] = be16(clutch);
}
// A diesel's filter: 25 g of soot, 400 km since the last of 123 burn-offs, 18.50 l used since then; the DDE 8 with its whole record
static void filterValues(Car& c) {
    static const struct { unsigned id; const char* v; } k[] = {{0x467E, "00 00 00 00"}, {0x44BE, "06 66"}, {0x44EF, "1F 40"}, {0x44F8, "59 68"}, {0x44BF, "00 06 1A 80"}, {0x44C7, "01 90"},
                                                               {0x44B8, "00 7B"}, {0x44C2, "00"}, {0x44BB, "00"}, {0x44BC, "07 3A"}};
    for (size_t i = 0; i < sizeof k / sizeof *k; ++i) c.did[k[i].id] = hex(k[i].v);
    if (!c.isNew()) return;
    Bytes b;
    for (int i = 3; i < 90; ++i) b.push_back(i * 7 + 1);
    b[kBurnCount8 - 3] = 0; b[kBurnCount8 - 2] = 0x7B;
    c.did[0x5FB4] = b;
}
static Car passed(uint32_t index) { Car k(index); k.saved = true; k.savedIndex = index; k.savedWay = kByMost; return k; }
static Car xdrive(uint32_t index = 0x0F13F0) {
    Car k = passed(index);
    k.others[kBrakes] = 0x0F1060; k.others[kTransferCase] = 0x0F1480; k.others[kGearbox] = 0x0F14B0;
    return k;
}

