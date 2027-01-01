// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// For the installer: which engine and gearbox are in this car, and which apps fit them. nbt-car-control --who FOLDER prints it and ends.
// It asks up to four units for their index (22 F150), each at most twice. Nothing else is sent, and no file is read but FOLDER/gateway.
//   who: way most|ethernet|none|busy          none: the car was not reached; busy: one of the pages is open, or holds the flap
//   who: engine|gearbox|case|brakes INDEX known|other      or: silent. INDEX 000000: it refused, so nobody knows what is there
//   who: refused UNIT CODE                    only for the log. 25: the gateway says that nobody answers there, so the unit is silent
//   who: name TEXT                            the engine, if it is known
//   who: fits KEY yes|no|unknown              KEY: as in the installer (installer/headunit.py)
//   who: end                                  without this line something went wrong
#ifndef CAR_CONTROL_WHO_HPP
#define CAR_CONTROL_WHO_HPP
#include <stdio.h>
#include <string>
#include "link.hpp"
#include "shared.hpp"
#include "units.hpp"

namespace control {
inline const char* engineName(int family) {                 // in the order of Family
    static const char* const k[kFamilies] = {"", "petrol, N52", "petrol, N54", "petrol, N55", "petrol, N20 or N26", "petrol, N13", "petrol, S55", "petrol, N63",
        "petrol, S63", "petrol, N74", "petrol, B38, B48 or B58", "diesel, N47, N57, B37 or B47", "diesel, B47 or B57"};
    return family > 0 && family < kFamilies ? k[family] : "";
}
struct Found {
    enum { kSilentUnit, kOther, kKnown } state;
    uint32_t index;
    int refused;
    Found() : state(kSilentUnit), index(0), refused(0) {}
};
const int kNobodyThere = 0x25;                              // no response from subnet component
inline Found whoIs(Link& link, uint8_t unit, bool (*known)(uint32_t)) {
    Found f;
    Bytes q(3, 0x22);
    q[1] = 0xF1;
    q[2] = 0x50;
    for (int turn = 0; turn < 2 && mayAsk(unit, q); ++turn) {
        const Reply r = link.ask(unit, q, kReadMs);
        if (r.kind == Reply::kSilent || r.kind == Reply::kNotSent) continue;
        f.refused = r.kind == Reply::kRefusal ? r.code : 0;
        if (f.refused == kNobodyThere) continue;
        f.state = Found::kOther;
        if (r.kind != Reply::kOk || r.d.size() < 6) break;
        size_t at = 3;
        while (at + 3 < r.d.size() && !r.d[at]) ++at;        // some units put zeros in front of the three bytes
        f.index = (uint32_t)r.d[at] << 16 | r.d[at + 1] << 8 | r.d[at + 2];
        if (known(f.index)) f.state = Found::kKnown;
        break;
    }
    return f;
}
inline bool knownEngine(uint32_t i) { return engineOf(i) != NULL; }
inline std::string who(Link& link) {
    std::string out;
    char s[120];
    const int way = link.way();
    snprintf(s, sizeof s, "who: way %s\n", way == kByMost ? "most" : way == kByEthernet ? "ethernet" : "none");
    out += s;
    if (way == kByMost || way == kByEthernet) {
        static const struct { const char* name; uint8_t unit; bool (*known)(uint32_t); } kAll[] = {
            {"engine", kEngineUnit, &knownEngine}, {"gearbox", kGearbox, &knownGearbox}, {"case", kTransferCase, &knownCase}, {"brakes", kBrakes, &knownBrakes}};
        Found f[4];
        for (int i = 0; i < 4; ++i) {
            f[i] = whoIs(link, kAll[i].unit, kAll[i].known);
            if (f[i].state == Found::kSilentUnit) snprintf(s, sizeof s, "who: %s silent\n", kAll[i].name);
            else snprintf(s, sizeof s, "who: %s %06X %s\n", kAll[i].name, (unsigned)f[i].index, f[i].state == Found::kKnown ? "known" : "other");
            out += s;
            if (f[i].refused) { snprintf(s, sizeof s, "who: refused %s %02X\n", kAll[i].name, f[i].refused); out += s; }
            if (!i && f[0].state == Found::kSilentUnit) break;      // the ignition is off: the others would say nothing that counts
        }
        const Engine* e = engineOf(f[0].index);
        if (e) out += std::string("who: name ") + engineName(e->family) + "\n";
        const char *const no = "no", *const yes = "yes", *const unknown = "unknown";
        const bool diesel = e && isDiesel(e->family);
        const char* const values = !e ? unknown : diesel || tellsPetrol(e->index) ? yes : no;
        const bool all = f[1].state == Found::kKnown && f[2].state == Found::kKnown && f[3].state == Found::kKnown, engine = f[0].state != Found::kSilentUnit;
        const char* const fits[][2] = {
            {"flap", !e ? unknown : e->flap == kNoFlap ? no : yes},
            {"drive", !engine || f[3].state == Found::kSilentUnit ? unknown : all ? yes : no},       // no brakes: then the silence of the others says nothing either
            {"tune", !e ? unknown : diesel || e->second ? no : yes},
            {"filter", !e ? unknown : diesel ? yes : no},
            {"turbo", values}, {"injection", values}, {"battery", values},
            {"gearbox", !engine ? unknown : f[1].state == Found::kKnown ? yes : f[1].state == Found::kOther ? unknown : no}};
        for (size_t i = 0; i < sizeof fits / sizeof *fits; ++i) out += std::string("who: fits ") + fits[i][0] + " " + fits[i][1] + "\n";
    }
    return out + "who: end\n";
}
}  // namespace control
#endif
