// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// One question to a control unit and its answer, whichever way it goes, and the two ways' forms. No input or output here: tests/test_control.cpp.
#ifndef CAR_CONTROL_LINK_HPP
#define CAR_CONTROL_LINK_HPP
#include <string.h>
#include "units.hpp"

namespace control {
struct Reply {
    enum Kind { kSilent, kOk, kRefusal, kNotSent } kind;
    int code;                                // the refusal's
    Bytes d;                                 // the whole answer, its first byte = the question's + 40 hex
    Reply(Kind k = kSilent, int c = 0) : kind(k), code(c) {}
    bool ok(size_t size) const { return kind == kOk && d.size() == size; }
};
class Link {
public:
    virtual ~Link() {}
    virtual Reply ask(uint8_t unit, const Bytes& question, unsigned waitMs) = 0;
    virtual int way() = 0;                   // Way
};
enum { kReadMs = 1000, kCommandMs = 2000, kPendingMs = 5000, kLongestMs = 12000 };

enum Match { kOther, kPositive, kNegative, kPending };
inline Match match(const Bytes& q, const uint8_t* p, size_t n, int& code) {
    if (n == 3 && p[0] == 0x7F && p[1] == q[0]) { code = p[2]; return p[2] == 0x78 ? kPending : kNegative; }
    if (!n || p[0] != (uint8_t)(q[0] + 0x40)) return kOther;
    size_t echo = 0;
    switch (q[0]) {
        case 0x01: echo = 1; break;
        case 0x22: case 0x2E: echo = 2; break;
        case 0x2C: case 0x2F: echo = q.size() - 1 < 3 ? q.size() - 1 : 3; break;
        case 0x23: return n == (size_t)q[6] + 1 ? kPositive : kOther;       // it names no address
        case 0x3E: return n >= 2 && p[1] == 0x3D ? kPositive : kOther;
    }
    return n > echo && !memcmp(p + 1, &q[1], echo) ? kPositive : kOther;
}

// ---- by MOST: a routine of the car's gateway hands the question on ----
enum { kMostBlock = 0x06, kMostInst = 0xF0, kMostFunction = 0x050, kMostStatus = 0xC };
inline Bytes tunnelQuestion(uint8_t unit, const Bytes& q) {
    static const uint8_t head[] = {0x63, 0xF0, 0x31, 0x01, 0x0F, 0x0B};
    Bytes b(head, head + sizeof head);
    b.push_back(unit);
    b.push_back((uint8_t)(q.size() >> 8));
    b.push_back((uint8_t)q.size());
    b.insert(b.end(), q.begin(), q.end());
    return b;
}
// The unit's answer inside p, or a refusal of the gateway itself (code).
inline bool tunnelAnswer(uint8_t unit, const uint8_t* p, size_t n, const uint8_t*& in, size_t& size, int& code) {
    static const uint8_t head[] = {0xF0, 0x63, 0x71, 0x01, 0x0F, 0x0B};
    code = 0;
    if (n == 5 && p[0] == 0xF0 && p[1] == 0x63 && p[2] == 0x7F && p[3] == 0x31) { code = p[4]; return true; }
    if (n < 9 || memcmp(p, head, sizeof head) || p[6] != unit) return false;
    size = p[7] << 8 | p[8];
    in = p + 9;
    return size && size == n - 9;
}

// ---- by Ethernet: the gateway's diagnostic port ----
enum { kEthernetPort = 6801, kTester = 0xF4 };
inline Bytes ethernetQuestion(uint8_t unit, const Bytes& q) {
    const uint32_t n = (uint32_t)q.size() + 2;
    const uint8_t head[] = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n, 0, 1, kTester, unit};
    Bytes b(head, head + sizeof head);
    b.insert(b.end(), q.begin(), q.end());
    return b;
}
// Takes one whole message off the front of in. 1: an answer of that unit, 0: something else, -1: not complete yet, -2: not this protocol
inline int ethernetNext(uint8_t unit, Bytes& in, Bytes& answer) {
    if (in.size() < 6) return -1;
    const uint32_t n = (uint32_t)in[0] << 24 | in[1] << 16 | in[2] << 8 | in[3];
    if (n > 4096) return -2;
    if (in.size() < 6 + n) return -1;
    const bool mine = in[4] == 0 && in[5] == 1 && n > 2 && in[6] == unit && in[7] == kTester;
    if (mine) answer.assign(in.begin() + 8, in.begin() + 6 + n);
    in.erase(in.begin(), in.begin() + 6 + n);
    return mine ? 1 : 0;
}
}  // namespace control
#endif
