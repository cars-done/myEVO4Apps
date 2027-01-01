// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "control.hpp"
#include <algorithm>
#include <stdarg.h>

namespace control {
namespace {
Bytes bytes(int n, ...) {
    Bytes b;
    va_list ap;
    va_start(ap, n);
    while (n--) b.push_back((uint8_t)va_arg(ap, int));
    va_end(ap);
    return b;
}
uint32_t mark(uint32_t ms) { return ms ? ms : 1; }        // 0 means never
unsigned be(const Bytes& d, size_t at, size_t n) {
    unsigned v = 0;
    while (n--) v = v << 8 | d[at++];
    return v;
}
// Flap: the units forget a command after 20 s, but MHD's own seems to stay. "Close" is given back where the exhaust gas needs the way.
enum { kAgainMs = 12000, kLapseMs = 20000, kHighRpm = 4000, kLowRpm = 3500, kRunningRpm = 400, kOffMs = 5000, kNotNowMs = 5000, kNotNowMaxMs = 60000,
       kLetMs = 1000, kOweMs = 5000, kOweMaxMs = 120000 };
enum { kMhdFlap = 2 };                                    // Flap::type besides kVacuum and kElectric
// The units may still do what they were told: no answer, not sent, or not now. A refusal means that there is nothing to take back.
bool mayStay(int why) { return why == kNoAnswer || why == kNoConnection || why == kNotNow; }
}  // namespace

Control::Control(Link& link, World& world)
    : link_(link), world_(world), engine_(NULL), started_(false), plainRefused_(false), grouped_(false), listPage_(kPageNone), noGroup_(0), listBad_(0), listMs_(0), retryMs_(0), lastWay_(kConnecting), publishMs_(0), rpmWay_(0), speedWay_(0), silentMs_(0), identifyMs_(0),
      driveMs_(0), tuneMs_(0), soundMs_(0), filterMs_(0), slowMs_(0), switch_(0), lastSince_(kUnknown), drops_(0), burning_(false), blocked_(false), askedFor_(false), hotMs_(0), doneMs_(0),
      valuesMs_(0), quietMs_(0), valuesPage_(kPageNone), gearbox_(0), gearboxMs_(0), six_(false) {
    memset(&flap_, 0, sizeof flap_);
    memset(toldMs_, 0, sizeof toldMs_);
    memset(toldTimes_, 0, sizeof toldTimes_);
    brief_ = false;
    code_ = others_ = listBusy_ = 0;
    valuesForget();
    st_.v[sFlap] = world_.flapOwed();
    if (st_.v[sFlap] != kCarDecides) {                     // the program before this one ended without giving MHD's flap back
        flap_.type = kMhdFlap;
        flap_.touched = flap_.owed = true;
        flap_.owedFrom = world_.now();
    }
}

bool Control::due(uint32_t& last, unsigned ms) {
    const uint32_t now = world_.now();
    if (last && now - last < ms) return false;
    last = mark(now);
    return true;
}

Reply Control::ask(uint8_t unit, const Bytes& q, unsigned ms) {
    if (!mayAsk(unit, q) || (isCommand(q) && !st_.v[sPassed] && !isGiveBack(q))) {
        world_.log("refused here: this program may not send that");
        return Reply(Reply::kNotSent);
    }
    const uint32_t from = world_.now();
    if (from - publishMs_ >= 700) { publishMs_ = from; world_.publish(st_); }      // the page has to see that we are alive
    const Reply r = link_.ask(unit, q, ms);
    code_ = r.kind == Reply::kRefusal ? r.code : 0;
    if (r.kind == Reply::kSilent) silentMs_ = mark(world_.now());
    if (brief_ && r.kind != Reply::kSilent) return r;
    char s[200];
    int n = snprintf(s, sizeof s, "%02X <", unit);
    for (size_t i = 0; i < q.size() && i < 12; ++i) n += snprintf(s + n, sizeof s - n, " %02X", q[i]);
    n += snprintf(s + n, sizeof s - n, " > ");
    if (r.kind == Reply::kOk)
        for (size_t i = 0; i < r.d.size() && i < 24; ++i) n += snprintf(s + n, sizeof s - n, "%02X ", r.d[i]);
    else n += snprintf(s + n, sizeof s - n, r.kind == Reply::kRefusal ? "refused %02X " : r.kind == Reply::kSilent ? "no answer " : "not sent ", r.code);
    snprintf(s + n, sizeof s - n, "(%u ms)", (unsigned)(world_.now() - from));
    world_.log(s);
    return r;
}
Reply Control::read(uint8_t unit, unsigned id) { return ask(unit, bytes(3, 0x22, id >> 8, id & 0xFF), kReadMs); }
int Control::number(uint8_t unit, unsigned id, size_t n, bool isSigned) {
    const Reply r = read(unit, id);
    if (!r.ok(3 + n)) return kUnknown;
    const unsigned v = be(r.d, 3, n);
    return isSigned && n == 2 ? (int16_t)v : (int)v;
}
static bool notNow(int code) { return code == 0x22 || code == 0x21; }
int Control::whyOf(const Reply& r) {
    st_.v[sCode] = r.kind == Reply::kRefusal ? r.code : 0;
    switch (r.kind) {
        case Reply::kOk: return kDone;
        case Reply::kSilent: return kNoAnswer;
        case Reply::kNotSent: return kNoConnection;
        default: return notNow(r.code) ? kNotNow : kRefused;
    }
}

// The index of BMW's description. Some units put zeros in front of the three bytes.
bool Control::index(uint8_t unit, uint32_t& out, Reply* why) {
    const Reply r = read(unit, 0xF150);
    if (why) *why = r;
    if (r.kind != Reply::kOk || r.d.size() < 6) return false;
    size_t at = 3;
    while (at + 3 < r.d.size() && !r.d[at]) ++at;
    out = be(r.d, at, 3);
    return out != 0;
}

// ---- engine speed and road speed ----
// A diesel answers a plain question for a value with a refusal, but puts it into a list of the asker's: empty it, add the value, read it.
bool Control::listed(unsigned id, size_t n, unsigned& out) {
    if (grouped_) {                                        // this turn's list has it, or the unit does not know it
        for (size_t i = 0; i < list_.size(); ++i) if (list_[i].id == id) { out = list_[i].raw; return true; }
        return false;
    }
    if (!plainRefused_) {
        const Reply r = read(kEngineUnit, id);
        if (r.ok(3 + n)) { out = be(r.d, 3, n); return true; }
        if (r.kind != Reply::kRefusal || r.code != 0x31 || !engine_ || engine_->family != kDde7) return false;
        plainRefused_ = true;
    }
    if (listClear().kind == Reply::kSilent || listAdd(id, (int)n).kind != Reply::kOk) return false;
    const Reply r = read(kEngineUnit, 0xF303);
    if (!r.ok(3 + n)) return false;
    out = be(r.d, 3, n);
    return true;
}
// That takes three questions for each value, 0.2 s. So all values of a page go into one list, which the unit keeps, and then one question reads them all.
// The list is made with the same questions, one value after the other. Not seen in a car yet: a unit that does not take it is asked as before, one by one.
Reply Control::listClear() { listMs_ = 0; return ask(kEngineUnit, bytes(4, 0x2C, 3, 0xF3, 3), kReadMs); }      // a refusal: it was empty
Reply Control::listAdd(unsigned id, int n) { return ask(kEngineUnit, bytes(8, 0x2C, 1, 0xF3, 3, id >> 8, id & 0xFF, 1, n), kReadMs); }
bool Control::listHas(unsigned id) const {
    for (size_t i = 0; i < list_.size(); ++i) if (list_[i].id == id) return true;
    for (size_t i = 0; i < missing_.size(); ++i) if (missing_[i] == id) return true;
    return false;
}
bool Control::group(int page, const std::vector<Listed>& want) {
    grouped_ = false;
    if (!plainRefused_ || noGroup_ >> page & 1 || want.empty()) return false;
    if (page != listPage_) { listPage_ = page; listBad_ = listBusy_ = 0; listMs_ = retryMs_ = 0; missing_.clear(); }
    bool again = !listMs_ || world_.now() - listMs_ > 60000u;      // now and then anew: another tester may have changed it
    for (int round = 0; round < 3; ++round) {
        if (again) { list_.clear(); if (listClear().kind == Reply::kSilent) return false; }
        again = false;
        std::vector<Listed> refused;
        for (size_t i = 0; i < want.size(); ++i) {
            if (listHas(want[i].id)) continue;
            const Reply r = listAdd(want[i].id, want[i].bytes);
            if (r.kind == Reply::kSilent || r.kind == Reply::kNotSent) { listMs_ = 0; return false; }
            if (notNow(code_) && ++listBusy_ <= 5) { listMs_ = 0; return false; }      // that says nothing about this value
            if (r.kind == Reply::kOk) list_.push_back(want[i]);
            else if (list_.empty()) missing_.push_back(want[i].id);
            else refused.push_back(want[i]);
        }
        for (size_t i = 0; i < refused.size(); ++i) {      // does the unit not know this value, or does it only not want it in a longer list?
            if (listClear().kind == Reply::kSilent) return false;
            const Reply r = listAdd(refused[i].id, refused[i].bytes);
            if (r.kind == Reply::kSilent || r.kind == Reply::kNotSent) return false;
            if (r.kind == Reply::kOk) { noGroup_ |= 1 << page; world_.log("the unit does not take this page's values in one list: one by one"); return false; }
            missing_.push_back(refused[i].id);
            again = true;
        }
        if (!again) break;
    }
    if (list_.empty()) return false;
    if (missing_.empty()) retryMs_ = 0;
    else if (!retryMs_) retryMs_ = mark(world_.now());
    else if (due(retryMs_, 30000))                         // what was refused once more, at the list's end
        for (size_t i = 0; i < want.size(); ++i) {
            const std::vector<unsigned>::iterator m = std::find(missing_.begin(), missing_.end(), want[i].id);
            if (m == missing_.end()) continue;
            const Reply r = listAdd(want[i].id, want[i].bytes);
            if (r.kind == Reply::kSilent) { listMs_ = 0; return false; }
            if (r.kind == Reply::kOk) { missing_.erase(m); list_.push_back(want[i]); }
        }
    if (!listMs_) listMs_ = mark(world_.now());
    const Reply r = read(kEngineUnit, 0xF303);
    size_t size = 0, at = 3;
    for (size_t i = 0; i < list_.size(); ++i) size += list_[i].bytes;
    if (!r.ok(3 + size)) {
        listMs_ = 0;
        if (r.kind != Reply::kSilent && r.kind != Reply::kNotSent && ++listBad_ >= 2) { noGroup_ |= 1 << page; world_.log("the unit's list is not as it was made: one by one"); }
        return false;
    }
    listBad_ = 0;
    for (size_t i = 0; i < list_.size(); at += list_[i++].bytes) list_[i].raw = be(r.d, at, list_[i].bytes);
    return grouped_ = true;
}
int Control::general(uint8_t pid, unsigned id, unsigned per, int& way) {
    if (way != 2) {
        const Reply r = ask(kEngineUnit, bytes(2, 1, pid), kReadMs);
        const size_t n = pid == 0x0C ? 2 : 1;
        if (r.ok(2 + n) && !(n == 2 && be(r.d, 2, 2) == 0xFFFF) && !(n == 1 && r.d[2] == 0xFF)) {
            way = 1;
            return n == 2 ? (int)be(r.d, 2, 2) / 4 : r.d[2];
        }
        if (way == 1) return kUnknown;
    }
    unsigned raw;
    if (!id || !listed(id, 2, raw) || raw == 0xFFFF) return kUnknown;
    way = 2;
    return (int)((raw + per - 1) / per);                  // rounded up: a car that rolls is not standing
}
int Control::rpm() { return general(0x0C, engine_ ? engine_->rpmId : 0, engine_ ? engine_->rpmPer : 1, rpmWay_); }
int Control::speed() { return general(0x0D, engine_ ? engine_->speedId : 0, engine_ ? engine_->speedPer : 1, speedWay_); }

// ---- which car ----
void Control::identify() {
    const int now = link_.way();
    st_.v[sWay] = now;
    if ((now == kByMost || now == kByEthernet) && now != lastWay_) {      // the test counts for the way it went
        lastWay_ = now;
        st_.v[sIndex] = st_.v[sPassed] = 0;
        st_.v[sTest] = kNoTest;
        identifyMs_ = 0;
    }
    if (st_.v[sIndex] || !due(identifyMs_, 3000) || (st_.v[sWay] != kByMost && st_.v[sWay] != kByEthernet)) return;
    uint32_t i;
    if (!index(kEngineUnit, i)) return;
    engine_ = engineOf(i);
    st_.v[sIndex] = (int)i;
    st_.v[sEngine] = engine_ ? (int)engine_->family : (int)kUnknownEngine;
    st_.v[sFlapKind] = engine_ ? (int)engine_->flap : (int)kNoFlap;
    uint32_t was;
    int way;
    st_.v[sPassed] = engine_ && world_.passedLoad(was, way) && was == i && way == st_.v[sWay];
    if (st_.v[sPassed]) st_.v[sTest] = kPassed;
}

// The connection test only reads. It has to pass once in a car before anything may be changed there, and the last test counts.
void Control::test() {
    world_.passedForget();
    for (int i = sStepEngine; i <= sStepGearbox; ++i) st_.v[i] = kNotTried;
    st_.v[sTest] = kTesting;
    st_.v[sPassed] = 0;
    st_.v[sIndex] = 0;
    engine_ = NULL;
    plainRefused_ = false;
    others_ = 0;
    rpmWay_ = speedWay_ = gearbox_ = 0;
    st_.v[sWay] = lastWay_ = link_.way();
    world_.publish(st_);
    struct Line { static int of(const Reply& r) { return r.kind == Reply::kOk || r.kind == Reply::kRefusal ? kStepWrong : kStepSilent; } };
    Reply r;
    uint32_t i = 0;
    bool good = index(kEngineUnit, i, &r);
    if (good) {
        engine_ = engineOf(i);
        st_.v[sIndex] = (int)i;
        st_.v[sEngine] = engine_ ? (int)engine_->family : (int)kUnknownEngine;
        st_.v[sFlapKind] = engine_ ? (int)engine_->flap : (int)kNoFlap;
    }
    st_.v[sStepEngine] = good ? engine_ ? kStepOk : kStepWrong : Line::of(r);
    world_.publish(st_);
    good = good && engine_;
    if (st_.v[sIndex]) {
        int same = 0, silent = 0;
        for (int k = 0; k < 5; ++k) {
            uint32_t j = 0;
            if (index(kEngineUnit, j, &r) && j == i) ++same;
            else if (r.kind == Reply::kSilent) ++silent;
        }
        st_.v[sStepRepeat] = same == 5 ? kStepOk : silent ? kStepSilent : kStepWrong;
        good = good && same == 5;
        world_.publish(st_);
        r = read(kEngineUnit, 0xFFFF);                     // there is no such value: a refusal has to come back as one
        st_.v[sStepRefusal] = r.kind == Reply::kRefusal ? kStepOk : Line::of(r);
        good = good && r.kind == Reply::kRefusal;
        world_.publish(st_);
        const uint32_t before = silentMs_;
        const int turns = rpm(), kmh = speed();
        const bool plausible = turns != kUnknown && turns <= 9000 && kmh != kUnknown && kmh <= 300;
        st_.v[sStepSpeed] = plausible ? kStepOk : silentMs_ != before ? kStepSilent : kStepWrong;
        good = good && plausible;
        world_.publish(st_);
        static const struct { uint8_t unit; int field; bool (*known)(uint32_t); } kOthers[] = {
            {kBrakes, sStepBrakes, &knownBrakes}, {kTransferCase, sStepCase, &knownCase}, {kGearbox, sStepGearbox, &knownGearbox}};
        for (int k = 0; k < 3; ++k) {                      // only xDrive needs these: they do not decide the test
            uint32_t j;
            const bool there = index(kOthers[k].unit, j, &r);
            st_.v[kOthers[k].field] = there ? kOthers[k].known(j) ? kStepOk : kStepWrong : Line::of(r);
            world_.publish(st_);
        }
        // for the log only: what the pages will need
        if (st_.v[sStepBrakes] == kStepOk) read(kBrakes, 0xDBE1);
        if (st_.v[sStepCase] == kStepOk) { read(kTransferCase, 0x4002); read(kTransferCase, 0x4004); }
        if (st_.v[sStepGearbox] == kStepOk) { read(kGearbox, 0xDA27); read(kGearbox, 0xDA12); read(kGearbox, 0xDA22); }
        if (engine_ && engine_->second) index(kEngineUnit2, i);
        if (engine_ && engine_->flap == kFlapPercent) read(kEngineUnit, 0x62FD);
        unsigned soot;
        if (engine_ && isDiesel(engine_->family)) listed(0x44BE, 2, soot);
    }
    st_.v[sWay] = link_.way();
    st_.v[sPassed] = good;
    st_.v[sTest] = good ? kPassed : kFailed;
    if (good) world_.passedSave((uint32_t)st_.v[sIndex], st_.v[sWay]);
    world_.log(good ? "connection test: passed" : "connection test: failed");
}

int Control::mayPress() {
    if (st_.v[sWay] != kByMost && st_.v[sWay] != kByEthernet) return kNoConnection;
    if (!st_.v[sIndex]) return kNoAnswer;
    if (!engine_) return kNotThisCar;
    return st_.v[sPassed] ? kFine : kTestFirst;
}

// ---- exhaust flap ----
Bytes Control::flapQuestion(int want, int type) const {
    const bool open = want == kHeldOpen;
    if (type == kMhdFlap) return bytes(3, 0x2F, 2, want == kCarDecides ? 0 : open ? 1 : 2);                    // MHD's own
    const bool electric = engine_->flap == kFlapPercent || engine_->flap == kFlapS55 || (engine_->flap == kFlapBoth && type == kElectric);
    if (want == kCarDecides) return electric ? bytes(4, 0x2F, 0x60, 0xFD, 0) : bytes(4, 0x2F, 0x60, 0xC1, 0);
    if (engine_->flap == kFlapPercent) return open ? bytes(6, 0x2F, 0x60, 0xFD, 3, 0x03, 0xE8) : bytes(6, 0x2F, 0x60, 0xFD, 3, 0x23, 0x28);
    // 10 % and 90 %: the middle of the two ranges BMW gives for open and closed. 0A: 20 s, as BMW's own default
    if (electric) return open ? bytes(8, 0x2F, 0x60, 0xFD, 3, 0x19, 0x9A, 0x0A, 0xFF) : bytes(8, 0x2F, 0x60, 0xFD, 3, 0xE6, 0x66, 0x0A, 0xFF);
    Bytes b = bytes(7, 0x2F, 0x60, 0xC1, 3, 0xFF, open ? 0 : 1, 0x0A);                                  // 1: vacuum on
    if (engine_->flap == kFlapBoth) b.push_back(0xFF);
    return b;
}
int Control::flapSend(int want) {
    if (!engine_ && flap_.type != kMhdFlap) return kNoConnection;
    int why = whyOf(ask(kEngineUnit, flapQuestion(want, flap_.type), kCommandMs));
    if (flap_.type != kMhdFlap && engine_->second && (why == kDone || want == kCarDecides)) {
        const int other = whyOf(ask(kEngineUnit2, flapQuestion(want, flap_.type), kCommandMs));
        if (why == kDone || (want == kCarDecides && mayStay(other))) why = other;      // given back only if neither may still hold it
    }
    return why;
}
void Control::flapBack(int why) {
    const Flap was = flap_;
    int back = kDone;
    if (was.touched) {
        back = flapSend(kCarDecides);
        if (back == kNoAnswer) back = flapSend(kCarDecides);      // else the units let go after 20 s
    }
    memset(&flap_, 0, sizeof flap_);
    flap_.type = was.type;
    if (was.type == kMhdFlap && was.touched) {
        if (mayStay(back)) {                               // it does not lapse, so flapTick tries again. The page still shows what is held
            flap_.touched = flap_.owed = true;
            flap_.owedMs = mark(world_.now());
            flap_.owedFrom = was.owed ? was.owedFrom : flap_.owedMs;
            if (!was.owed && was.want != kCarDecides && why == kNoAnswer && !was.high && !was.waitMs) st_.v[sFlap] = was.want;      // the command may have arrived
            st_.v[sFlapWhy] = back;
            return;
        }
        world_.flapOwe(kCarDecides);
    }
    st_.v[sFlap] = kCarDecides;
    st_.v[sFlapWhy] = why;
}
void Control::flapTick() {
    const uint32_t now = world_.now();
    if (flap_.want == kCarDecides) {
        const bool late = flap_.owed && now - flap_.owedFrom >= kOweMaxMs;
        if (flap_.owed && engine_ && (!flap_.owedMs || now - flap_.owedMs >= kOweMs)) flapBack(kDone);
        flap_.late = flap_.owed && late;
        return;
    }
    if (!flap_.rpmMs || now - flap_.rpmMs >= (flap_.want == kHeldClosed ? 400u : 1500u)) {
        flap_.rpmMs = mark(now);
        const int turns = rpm();
        if (turns == kUnknown) {
            if (++flap_.tries >= 3) flapBack(kNoAnswer);
            return;                                        // a command only right after a look at the engine
        }
        flap_.tries = 0;
        if (turns < kRunningRpm) {
            if (!flap_.touched) { flapBack(kEngineOff); return; }
            if (!flap_.offMs) flap_.offMs = mark(now);
            else if (now - flap_.offMs >= kOffMs) flapBack(kEngineOff);
            return;
        }
        flap_.offMs = 0;
        if (flap_.want == kHeldClosed && !flap_.high && turns > kHighRpm) {
            flap_.high = true;
            flap_.held = false;
            flap_.letting = flap_.touched;                 // also after a "not now": one of the units may still hold an earlier command
            flap_.letMs = 0;
            st_.v[sFlapWhy] = kPaused;
        } else if (flap_.high && turns < kLowRpm) {
            flap_.high = flap_.letting = false;
            flap_.sentMs = flap_.waitMs = 0;
        }
        if (flap_.letting && (!flap_.letMs || now - flap_.letMs >= kLetMs)) {
            flap_.letMs = mark(now);
            flap_.letting = mayStay(flapSend(kCarDecides)) && (flap_.type == kMhdFlap || now - flap_.sentMs < kLapseMs);
        }
        if (flap_.high && !flap_.letting) st_.v[sFlap] = kCarDecides;
    }
    if (flap_.high || flap_.offMs || flap_.tries) return;
    const unsigned pause = flap_.waitMs ? (unsigned)kNotNowMs : (unsigned)kAgainMs;
    if (flap_.sentMs && ((flap_.type == kMhdFlap && flap_.held) || world_.now() - flap_.sentMs < pause)) return;    // MHD's own does not lapse
    flap_.sentMs = mark(world_.now());
    if (flap_.type == kMhdFlap && !flap_.touched) world_.flapOwe(flap_.want);      // before it is sent: a crash must not lose it
    flap_.touched = true;
    const int why = flapSend(flap_.want);
    if (why == kDone) {
        flap_.held = true;
        flap_.waitMs = 0;
        if (flap_.type == kMhdFlap && st_.v[sFlap] != flap_.want) world_.flapOwe(flap_.want);
        st_.v[sFlap] = flap_.want;
        st_.v[sFlapWhy] = kDone;
    } else if (why == kNotNow) {                           // the engine wants the flap itself just now
        if (!flap_.waitMs) flap_.waitMs = mark(world_.now());
        flap_.held = false;
        if (flap_.type != kMhdFlap) st_.v[sFlap] = kCarDecides;      // MHD's command before this one still counts
        st_.v[sFlapWhy] = kNotNow;
        if (world_.now() - flap_.waitMs >= kNotNowMaxMs) flapBack(kNotNow);
    } else {
        const int code = st_.v[sCode];
        flapBack(why);
        st_.v[sCode] = code;
    }
}

// ---- xDrive: the brake unit's own switch for the transfer case, for this ignition cycle ----
int Control::driveState() {
    const int on = number(kBrakes, 0xDBE1, 1);
    const Reply r = read(kTransferCase, 0x4002);
    if (r.kind == Reply::kNotSent) return kDriveUnknown;
    if (on == kUnknown || on > 1 || !r.ok(7)) return r.kind == Reply::kSilent && on != kUnknown ? kDriveAsleep : kDriveUnknown;
    switch (r.d[5]) {
        case 0x20: case 0x21: return on == 1 ? kDriveAll : kDriveUnknown;
        case 0x28: case 0x70: return on == 0 ? kDriveRear : kDriveUnknown;
        case 0x60: case 0x61: case 0x62: return kDriveFallback;
        case 0xE0: return kDriveAsleep;
        case 0xE8: return on == 0 ? kDriveRear : kDriveUnknown;
    }
    return kDriveUnknown;
}
int Control::inPark() {
    const Reply r = read(kGearbox, 0xDA27);
    if (!r.ok(9) || r.d[3] || r.d[5] || r.d[6] || r.d[7] || (r.d[8] != 0 && r.d[8] != 3)) return kStateUnknown;      // the lever has to be at rest
    return r.d[4] == 1 ? kFine : r.d[4] >= 2 && r.d[4] <= 4 ? kNotInPark : kStateUnknown;
}
void Control::quiet() {
    while (silentMs_ && world_.now() - silentMs_ < 5000) {      // a late answer must not count for a new question
        world_.sleep(500);
        world_.publish(st_);
    }
}
int Control::driveSwitch(bool all) {
    quiet();
    uint32_t i;
    if (!index(kBrakes, i) || !knownBrakes(i) || !index(kTransferCase, i) || !knownCase(i) || !index(kGearbox, i) || !knownGearbox(i)) return kNotThisCar;
    const uint32_t from = world_.now(), silent = silentMs_;
    const int before = driveState();
    if (before == (all ? kDriveAll : kDriveRear)) return kAlready;
    if (!all) {                                            // back to all four wheels goes from any state
        if (before == kDriveFallback || before == kDriveUnknown) return kStateUnknown;
        const Reply s = read(kTransferCase, 0x4004);
        if (!s.ok(5)) return kStateUnknown;
        if (s.d[4] & 0xE0) return kCaseBusy;               // emergency controller, position unknown, protection
        if (s.d[3] == 3) return kCaseWorn;
        if (s.d[3] != 2) return kCaseBusy;
        if (before == kDriveAsleep) return kEngineOff;
    }
    const int park = inPark();
    if (park != kFine) return park;
    const int turns = rpm();
    if (turns == kUnknown) return kStateUnknown;
    if (turns < kRunningRpm) return kEngineOff;
    if (turns > 2000) return kEngineFast;
    const int kmh = speed();                               // last, so that it is the newest
    if (kmh == kUnknown) return kStateUnknown;
    if (kmh) return kMoving;
    if (silentMs_ != silent || world_.now() - from > 2500) return kNotNow;
    const Reply r = ask(kBrakes, bytes(4, 0x2E, 0xDB, 0xE1, all ? 1 : 0), kCommandMs);      // once, whatever happens
    if (r.kind == Reply::kRefusal || r.kind == Reply::kNotSent) return whyOf(r);
    for (int k = 0; k < 4; ++k) {
        world_.sleep(700);
        const int now = driveState();
        st_.v[sDrive] = now;
        if (now == (all ? kDriveAll : kDriveRear)) return kDone;
    }
    return kNotConfirmed;
}

// ---- tuned engines ----
int Control::still(bool cooling) {
    const int turns = rpm();
    if (turns == kUnknown) return kStateUnknown;
    if (cooling) return turns < kRunningRpm ? kEngineOff : kFine;
    if (turns > 2000) return kEngineFast;
    const int kmh = speed();
    return kmh == kUnknown ? kStateUnknown : kmh ? kMoving : kFine;
}
// BM3: its marker names the ROM, and only a ROM of the list has a known place for the map switch. What stands there has to be a map.
int Control::bm3Read(uint32_t& address) {
    const uint32_t m = kBm3Marker;
    if (!address) {
        Bytes marker;
        ask(kEngineUnit, bytes(4, 0x2C, 3, 0xF3, 1), kReadMs);
        Reply r = ask(kEngineUnit, bytes(11, 0x2C, 2, 0xF3, 1, 0x24, m >> 24, (m >> 16) & 0xFF, (m >> 8) & 0xFF, m & 0xFF, 0, kBm3MarkerSize), kReadMs);
        if (r.kind == Reply::kOk) {
            r = read(kEngineUnit, 0xF301);
            if (r.ok(3 + kBm3MarkerSize)) marker.assign(r.d.begin() + 3, r.d.end());
        }
        if (r.kind == Reply::kSilent) return kNoAnswer;
        while (marker.size() < kBm3MarkerSize) {           // refused: piece by piece from its place
            const uint32_t a = m + (uint32_t)marker.size();
            const size_t n = kBm3MarkerSize - marker.size() < 0x40 ? kBm3MarkerSize - marker.size() : 0x40;
            r = ask(kEngineUnit, bytes(7, 0x23, 0x14, a >> 24, (a >> 16) & 0xFF, (a >> 8) & 0xFF, a & 0xFF, (int)n), kReadMs);
            if (!r.ok(n + 1)) return whyOf(r);
            marker.insert(marker.end(), r.d.begin() + 1, r.d.end());
        }
        char rom[10];
        if (!bm3Rom(&marker[0], marker.size(), rom)) return kWrongRom;
        world_.log(rom);
        address = bm3Switch(rom);
        if (!address) return kWrongRom;
    }
    const uint32_t a = address;
    const Reply r = ask(kEngineUnit, bytes(7, 0x23, 0x14, a >> 24, (a >> 16) & 0xFF, (a >> 8) & 0xFF, a & 0xFF, 1), kReadMs);
    if (!r.ok(2)) return whyOf(r);
    if (r.d[1] > 3) { address = 0; return kWrongRom; }
    st_.v[sMap] = r.d[1] + 1;
    return kDone;
}
int Control::flasher(uint8_t what, uint8_t value) {
    const Bytes q = bytes(5, 0x2E, 0x69, what, value, (0x69 + what + value) & 0xFF);
    Reply r;
    for (int k = 0; k < 10; ++k) {                         // "busy" is a clear no, so it may be asked again; silence is not
        r = ask(kEngineUnit, q, kCommandMs);
        if (r.kind != Reply::kRefusal || r.code != 0x21) break;
        world_.sleep(200);
    }
    if (r.kind == Reply::kSilent || (r.kind == Reply::kRefusal && r.code == 0x69)) return kNotConfirmed;
    return whyOf(r);
}
int Control::mapSwitch(int map) {
    if (engine_->second || isDiesel(engine_->family)) return kNotThisCar;
    if (map < 1 || map > (want_.tune == kMgFlasher ? 5 : 4)) return kNotThisCar;
    if (want_.tune == kBm3 && engine_->family != kB48) return kNotThisCar;
    int why;
    if (want_.tune == kBm3) {
        switch_ = 0;                                       // read again from the beginning, right before it is written
        why = bm3Read(switch_);
        if (why != kDone) return why;
        if (st_.v[sMap] == map) return kAlready;
    }
    why = still(false);
    if (why != kFine) return why;
    if (want_.tune == kMhd) {
        const Reply r = ask(kEngineUnit, bytes(3, 0x2F, 1, map - 1), kCommandMs);
        why = r.kind == Reply::kSilent ? (int)kNotConfirmed : whyOf(r);
    } else if (want_.tune == kMgFlasher) {
        why = flasher(0x45, (uint8_t)(map - 1));
    } else if (want_.tune == kBm3) {
        const uint32_t a = switch_;
        const Reply r = ask(kEngineUnit, bytes(9, 0x3E, 0x14, a >> 24, (a >> 16) & 0xFF, (a >> 8) & 0xFF, a & 0xFF, 2, map - 1, 1), kCommandMs);
        if (r.kind == Reply::kRefusal || r.kind == Reply::kNotSent) return whyOf(r);
        st_.v[sMap] = kUnknown;
        bm3Read(switch_);
        return st_.v[sMap] == map ? kDone : kNotConfirmed;
    } else return kNotThisCar;
    st_.v[sMap] = why == kDone ? map : why == kNotConfirmed ? kUnknown : st_.v[sMap];
    return why;
}
int Control::burbles(int setting) {
    if (want_.tune != kMgFlasher || setting < 0 || setting > 5 || engine_->second || isDiesel(engine_->family)) return kNotThisCar;
    int why = still(false);
    if (why == kFine) why = flasher(0x46, (uint8_t)setting);
    if (why == kDone || why == kNotConfirmed) st_.v[sBurbles] = why == kDone ? setting : kUnknown;
    return why;
}
int Control::cooling(bool on) {
    if ((want_.tune != kMhd && want_.tune != kMgFlasher) || engine_->second || isDiesel(engine_->family)) return kNotThisCar;
    int why = on ? still(true) : (int)kFine;
    if (why != kFine) return why;
    if (want_.tune == kMhd) {
        const Reply r = ask(kEngineUnit, bytes(3, 0x2F, 3, on ? 1 : 0), kCommandMs);
        why = r.kind == Reply::kSilent ? (int)kNotConfirmed : whyOf(r);
    } else why = flasher(0x47, on ? 1 : 0);
    if (why == kDone || why == kNotConfirmed) st_.v[sCooling] = why == kDone ? (int)on : kUnknown;
    return why;
}
int Control::sound(bool on) {                              // BMW's own setting: 1 = the made sound is off
    if (engine_->flap != kFlapPercent) return kNotThisCar;
    const int now = number(kEngineUnit, 0x5FFD, 1);
    if (now != 0 && now != 1) return kStateUnknown;
    if (now == (on ? 0 : 1)) { st_.v[sSound] = on; return kAlready; }
    const Reply r = ask(kEngineUnit, bytes(4, 0x2E, 0x5F, 0xFD, on ? 0 : 1), 8000);
    if (r.kind == Reply::kRefusal || r.kind == Reply::kNotSent) return whyOf(r);
    const int then = number(kEngineUnit, 0x5FFD, 1);
    st_.v[sSound] = then == 0 ? 1 : then == 1 ? 0 : kUnknown;
    return then == (on ? 0 : 1) ? kDone : kNotConfirmed;
}
void Control::tuneTick() {
    if (want_.tune == kBm3 && engine_->family == kB48 && due(tuneMs_, 5000)) {
        const int why = bm3Read(switch_);
        if (why != kDone) { st_.v[sMap] = kUnknown; st_.v[sTuneWhy] = why; }
    }
}

// A page that asks all the time would fill the log in minutes, and what comes later would be missing: the first three times are written, then one in a minute.
bool Control::brief(uint32_t& told, unsigned char& times) {
    const uint32_t now = world_.now();
    if (times >= 3 && now - told < 60000) return true;
    if (times < 3) ++times;
    told = now;
    return false;
}

// ---- diesel particulate filter ----
// Burning: while the engine unit says so (bit 1 of its mode), and as long as the gas is still 450 degrees or hotter. It was completed when the
// distance since the last one starts again from the beginning (seen twice); without that, 3 min below 450 degrees is an interruption.
void Control::filterTick() {
    if (!due(filterMs_, !plainRefused_ ? 1000 : noGroup_ >> kPageFilter & 1 ? 1500 : 500)) return;
    struct Brief { bool& b; Brief(bool& x, bool on) : b(x) { b = on; } ~Brief() { b = false; } } quietly(brief_, brief(toldMs_[kValues], toldTimes_[kValues]));
    unsigned v;
    const uint32_t now = world_.now(), before = silentMs_;
    static const struct { unsigned id; int bytes; } kAll[] = {{0x467E, 4}, {0x44BE, 2}, {0x44EF, 2}, {0x44F8, 2}, {0x44BF, 4}, {0x44C7, 2}, {0x44B8, 2}, {0x44C2, 1}, {0x44BB, 1}, {0x44BC, 2}};
    std::vector<Listed> all;
    for (size_t i = 0; i < sizeof kAll / sizeof *kAll; ++i) all.push_back(Listed(kAll[i].id, kAll[i].bytes));
    group(kPageFilter, all);
    if (silentMs_ != before || !listed(0x467E, 4, v)) {
        st_.v[sFilter] = kFilterUnknown;
        for (int i = sSoot10; i <= sCount; ++i) st_.v[i] = kUnknown;
        slowMs_ = 0;
        return;
    }
    const bool says = v & 2;
    st_.v[sSoot10] = listed(0x44BE, 2, v) && v != 0xFFFF ? (int)((v * 10000u + 32768u) / 65536u) : kUnknown;                // 0.015259 g
    st_.v[sExhaust] = listed(0x44EF, 2, v) && v != 0xFFFF ? (int)((v * 31281u / 1000u + 500) / 1000u) - 50 : kUnknown;           // 0.031281, -50
    st_.v[sPressure] = listed(0x44F8, 2, v) && v != 0xFFFF ? (int)(((uint64_t)v * 45777u + 500000u) / 1000000u) - 1000 : kUnknown;   // hPa
    unsigned since = 0;
    const bool haveSince = listed(0x44BF, 4, since) && since < 100000000u;
    st_.v[sSinceKm] = haveSince ? (int)(since / 1000) : kUnknown;
    if (due(slowMs_, 15000)) {
        st_.v[sAverageKm] = listed(0x44C7, 2, v) && v != 0xFFFF ? (int)v : kUnknown;
        st_.v[sCount] = listed(0x44B8, 2, v) && v != 0xFFFF ? (int)v : kUnknown;
        if (listed(0x44C2, 1, v)) blocked_ = v != 0;
        askedFor_ = (listed(0x44BB, 1, v) && isAskedFor(v)) || (listed(0x44BC, 2, v) && v != 0xFFFF && v >= kBurnFuel);
    }
    if (haveSince) {
        if (lastSince_ != kUnknown && (int)(since / 100) + 5 < lastSince_) {
            if (++drops_ >= 2) {                           // completed: 500 m less than before, twice
                drops_ = 0;
                lastSince_ = (int)(since / 100);
                doneMs_ = mark(now);
                burning_ = false;
            }
        } else { drops_ = 0; lastSince_ = (int)(since / 100); }
    }
    const bool hot = st_.v[sExhaust] != kUnknown && st_.v[sExhaust] >= 450;
    int state = st_.v[sFilter];
    if (says && !doneMs_) { burning_ = true; hotMs_ = mark(now); }
    else if (burning_ && hot) hotMs_ = mark(now);
    if (doneMs_) {
        state = kFilterDone;
        if (now - doneMs_ > 600000u && !says) doneMs_ = 0;
    } else if (burning_) {
        state = kFilterBurning;
        if (now - hotMs_ >= 180000u) { burning_ = false; state = kFilterInterrupted; }
    } else if (askedFor_ && !blocked_) state = kFilterAskedFor;
    else if (state != kFilterInterrupted) state = blocked_ ? kFilterBlocked : kFilterNormal;
    st_.v[sFilter] = state;
}
// The button: asks the unit for a burn-off (units.hpp, isBurnOff). The unit then starts it itself on the road, when engine and exhaust are warm enough, with all
// its own checks. Nothing here heats, steers or ends it, and BMW's descriptions know no way to take the wish back.
int Control::burnOff() {
    if (engine_->second || !isDiesel(engine_->family)) return kNotThisCar;
    quiet();
    const uint32_t silent = silentMs_;
    unsigned mode, asked, lock, fuel, count, v;
    if (!listed(0x467E, 4, mode) || !listed(0x44BB, 1, asked) || !listed(0x44C2, 1, lock) || !listed(0x44BC, 2, fuel) || fuel == 0xFFFF)
        return silentMs_ != silent ? kNoAnswer : kStateUnknown;
    if (mode & 2 || isAskedFor(asked) || fuel >= kBurnFuel) return kAlready;
    if (lock) { blocked_ = true; return kLocked; }
    const Reply r = read(kEngineUnit, 0x5FB4);             // the record, for the log too
    for (size_t at = 0; r.kind == Reply::kOk && at < r.d.size() && at < 224; at += 32) {
        char s[128];
        int n = snprintf(s, sizeof s, "filter record %3u:", (unsigned)at);
        for (size_t i = at; i < at + 32 && i < r.d.size(); ++i) n += snprintf(s + n, sizeof s - n, " %02X", r.d[i]);
        world_.log(s);
    }
    Bytes q;
    if (engine_->family == kDde8) {                        // all of it goes back, so it has to be what we take it for: its count of burn-offs is the one that the unit tells
        if (r.kind != Reply::kOk || r.d.size() < kBurnLeast8 || r.d.size() > kBurnMost8 || !listed(0x44B8, 2, count)) return silentMs_ != silent ? kNoAnswer : kStateUnknown;
        const int differs = (int)be(r.d, kBurnCount8, 2) - (int)count;
        if (differs < -5 || differs > 5) { world_.log("the filter's record is not as we know it: nothing sent"); return kStateUnknown; }
        q = r.d;
        q[0] = 0x2E;
        for (int i = 0; i < 4; ++i) q[kBurnUnused8 + i] = 0;
    } else {
        q.assign(kBurnSize7, 0);
        q[0] = 0x2E; q[1] = 0x5F; q[2] = 0xB4; q[3] = 4; q[4] = 6; q[5] = 5;
    }
    const size_t at = engine_->family == kDde8 ? kBurnAt8 : kBurnAt7;
    q[at] = kBurnFuel >> 8;
    q[at + 1] = kBurnFuel & 0xFF;
    const int kmh = speed();                               // last, so that it is the newest
    if (kmh == kUnknown) return kStateUnknown;
    if (kmh) return kMoving;
    if (silentMs_ != silent) return kNotNow;
    const Reply a = ask(kEngineUnit, q, kCommandMs);       // once, whatever happens
    filterMs_ = slowMs_ = 0;
    if (a.kind == Reply::kRefusal || a.kind == Reply::kNotSent) return whyOf(a);
    for (int k = 0; k < 4; ++k) {
        world_.sleep(700);
        if ((listed(0x44BC, 2, v) && v != 0xFFFF && v >= fuel + 500) || (listed(0x44BB, 1, v) && isAskedFor(v)) || (listed(0x467E, 4, v) && v & 2)) return kDone;
    }
    return kNotConfirmed;
}

// The gearbox tells its oil's temperature and its converter clutch itself. Only one that we know is asked; one that says nothing may be a manual one,
// so it is not asked again for half a minute.
bool Control::gearboxThere() {
    if (!gearbox_ && due(gearboxMs_, 30000)) {
        uint32_t i = 0;
        Reply r;
        if (index(kGearbox, i, &r)) gearbox_ = knownGearbox(i) ? 1 : 2;
        else if (r.kind == Reply::kRefusal) gearbox_ = 2;
    }
    return gearbox_ == 1;
}
bool Control::gearboxTells(unsigned id, unsigned& out) {
    const Reply r = read(kGearbox, id);
    if (r.kind == Reply::kSilent) gearbox_ = 0;
    if (!r.ok(4) && !r.ok(5)) return false;
    out = be(r.d, 3, r.d.size() - 3);                      // two bytes by the description; its range would fit into one
    return true;
}

// ---- turbo, injection, battery, gearbox oil: only read. Diesels and most petrol engines; gearbox oil with every engine, from the gearbox ----
// A diesel that wants a list: all values of the page at once (group). Else one at a time, the one that is the most behind its time, so that boost moves
// while a temperature waits. The scales are those of BMW's descriptions.
void Control::valuesForget() {
    listMs_ = 0;
    memset(askedMs_, 0, sizeof askedMs_);
    memset(refused_, 0, sizeof refused_);
    memset(later_, 0, sizeof later_);
    quietMs_ = 0;
    boostNow_ = boostWant_ = outside_ = excited_ = load_ = engineOil_ = ownOil_ = kUnknown;
    for (int i = 0; i < 6; ++i) cylinder_[i] = learned_[i] = kUnknown;
    for (int i = sBoost; i <= sClutch; ++i) st_.v[i] = kUnknown;
}
enum { kOutside = -1, kNow = -2, kWanted = -3, kExcited = -4, kRawLoad = -5, kEngineOil = -6, kOwnOil = -7, kLearned = -20, kPetrol = 100 };       // fields that are not shown as they are; kLearned and the five after it. kPetrol: added to a page, its rows for petrol engines
static const struct Row { int page, field; unsigned id; int bytes; double per, plus; uint32_t every; } kRow[] = {
    {kPageTurbo, kOutside, 0x4CF0, 2, .03051804, 0, 60000}, {kPageTurbo, kNow, 0x4841, 2, .15259022, 0, 200}, {kPageTurbo, kWanted, 0x42C8, 2, .09155413, 0, 500},
    {kPageTurbo, sTurboRpm, 0x4D67, 2, 3.81475547, 0, 600}, {kPageTurbo, sAirMass, 0x47DC, 2, .1, 0, 600}, {kPageTurbo, sIntake, 0x4846, 2, .1, -273.14, 5000},
    {kPageTurbo, sCooled, 0x4843, 2, .01, -100, 3000},
    {kPageInjection, sRail, 0x4748, 2, .04577707, 0, 300}, {kPageInjection, sRailWant, 0x4715, 2, .04577707, 0, 800}, {kPageInjection, sQuantity10, 0x45D4, 2, .030518044, -1000, 600},
    {kPageInjection, sFuelTemp, 0x4459, 2, .01, -50, 5000},
    {kPageInjection, sCylinder100, 0x5570, 2, .30518044, -10000, 2500}, {kPageInjection, sCylinder100 + 1, 0x5571, 2, .30518044, -10000, 2500},
    {kPageInjection, sCylinder100 + 2, 0x5572, 2, .30518044, -10000, 2500}, {kPageInjection, sCylinder100 + 3, 0x5573, 2, .30518044, -10000, 2500},
    {kPageInjection, sCylinder100 + 4, 0x5574, 2, .30518044, -10000, 2500}, {kPageInjection, sCylinder100 + 5, 0x5575, 2, .30518044, -10000, 2500},
    {kPageInjection, kLearned, 0x5598, 2, .15259022, -5000, 4000}, {kPageInjection, kLearned + 1, 0x5599, 2, .15259022, -5000, 4000},
    {kPageInjection, kLearned + 2, 0x559A, 2, .15259022, -5000, 4000}, {kPageInjection, kLearned + 3, 0x559B, 2, .15259022, -5000, 4000},
    {kPageInjection, kLearned + 4, 0x559C, 2, .15259022, -5000, 4000}, {kPageInjection, kLearned + 5, 0x559D, 2, .15259022, -5000, 4000},
    {kPetrol + kPageInjection, sRail, 0x58EF, 2, .005, 0, 300}, {kPetrol + kPageInjection, sRailWant, 0x5837, 2, .005, 0, 800}, {kPetrol + kPageInjection, sQuantity10, 0x4522, 2, .2119478, 0, 600},
    {kPetrol + kPageInjection, sFuelTemp, 0x4AD5, 1, .75, -48, 5000}, {kPetrol + kPageInjection, sLambda100, 0x5889, 2, .0244140625, 0, 400}, {kPetrol + kPageInjection, sLambdaWant100, 0x5816, 2, .0244140625, 0, 1200},
    {kPetrol + kPageInjection, sMix100, 0x5806, 2, .30517578, -10000, 800}, {kPetrol + kPageInjection, sMixLearned100, 0x4A85, 2, .30517578, -10000, 5000},
    {kPageBattery, sVolt10, 0x428D, 2, .0025, 60, 600}, {kPageBattery, sAmpere10, 0x4286, 2, -.8, 2000, 400}, {kPageBattery, sBatteryTemp, 0x428C, 2, .00923705, -50, 10000},
    {kPageBattery, sOutsideTemp, 0x50A6, 2, .1, -273.14, 10000},
    {kPageBattery, sAlternator, 0x4290, 1, 1, 0, 800}, {kPageBattery, kExcited, 0x5356, 2, .005, 0, 1000}, {kPageBattery, kRawLoad, 0x425A, 2, .0030518, 0, 1500},
    {kPageGearbox, kEngineOil, 0x46F0, 1, 1, -40, 2000}, {kPageGearbox, kOwnOil, 0xDA12, 2, 1, -48, 2000}, {kPageGearbox, sClutch, 0xDA22, 2, 1, 0, 400},
    {kPetrol + kPageTurbo, kOutside, 0x4201, 2, .0390625, 0, 60000}, {kPetrol + kPageTurbo, kNow, 0x4205, 2, .078125, 0, 200}, {kPetrol + kPageTurbo, kWanted, 0x4AB0, 2, .0390625, 0, 500},
    {kPetrol + kPageTurbo, sBoostDrive10, 0x4AAB, 2, .0152587890625, 0, 600}, {kPetrol + kPageTurbo, sAirMass, 0x4ABC, 2, .1, 0, 600}, {kPetrol + kPageTurbo, sIntake, 0x580F, 1, .75, -48, 5000},
    {kPetrol + kPageTurbo, sCooled, 0x59D4, 2, .0234375, -273.15, 3000},
    {kPetrol + kPageBattery, sVolt10, 0x5853, 2, .01, 0, 600}, {kPetrol + kPageBattery, sAmpere10, 0x5852, 2, -.2, 2000, 400}, {kPetrol + kPageBattery, sBatteryTemp, 0x5854, 1, .75, -48, 10000},
    {kPetrol + kPageBattery, sOutsideTemp, 0x5817, 1, .75, -48, 10000}, {kPetrol + kPageBattery, sAlternator, 0x4604, 2, .125, 0, 800}, {kPetrol + kPageBattery, kExcited, 0x5887, 2, .005, 0, 1000},
    {kPetrol + kPageGearbox, kEngineOil, 0x4650, 1, .75, -48, 2000}, {kPetrol + kPageGearbox, kOwnOil, 0xDA12, 2, 1, -48, 2000}, {kPetrol + kPageGearbox, sClutch, 0xDA22, 2, 1, 0, 400}};

// The later DME 8 (seen with 0F2428, discussion 2) refuses some of these numbers. BMW's description has the same values there under others.
static const struct { unsigned id, other; double per; } kLaterDme[] = {{0x58EF, 0x5658, .02}, {0x5837, 0x56C1, .02}, {0x4604, 0x598A, .125}};
static int otherOf(int i) {
    for (int k = 0; k < 3; ++k) if (kRow[i].page > kPetrol && kRow[i].id == kLaterDme[k].id) return k;
    return -1;
}

// Is this row one to ask for now? told: every cylinder has had its turn; some: one of them was not 0
bool Control::valueWanted(int i, int rows, bool gearbox, bool told, bool some) const {
    if (kRow[i].page != rows) return false;
    const int f = kRow[i].field;
    if (f >= kLearned && f < kLearned + 6 && (!told || some)) return false;
    if (f == kRawLoad && excited_ != kUnknown) return false;       // the other one is the better
    if (f == kEngineOil && rows > kPetrol && !tellsPetrol(engine_->index)) return false;      // an older engine: only the gearbox itself is asked
    if (f == sAlternator && isFirstN55(engine_->index)) return false;      // without a unit there
    return f == kEngineOil ? ownOil_ == kUnknown : (f != kOwnOil && f != sClutch) || gearbox;
}
int Control::valueSize(int i) const {
    return kRow[i].field == sOutsideTemp && isLateDme8(engine_->index) ? 2 : kRow[i].field == kExcited && isFirstN55(engine_->index) ? 1 : kRow[i].bytes;
}
void Control::valueTake(int i, bool there, unsigned raw) {
    const int field = kRow[i].field, size = valueSize(i);
    double per = kRow[i].per, plus = kRow[i].plus;
    const int other = otherOf(i);
    if (other >= 0 && others_ >> other & 1) per = kLaterDme[other].per;
    if (field == sOutsideTemp && isLateDme8(engine_->index)) { per = .1; plus = -273.14; }
    if (field == kExcited && isFirstN55(engine_->index)) per = .390625;
    if (field == kNow && isEarlyDde7(engine_->index)) per = .09155413;
    if (engine_->family == kDde8 && field == sQuantity10) { per = .1; plus = -3276.7; }
    if (engine_->family == kDde8 && ((field >= sCylinder100 && field <= sCylinderLast) || (field >= kLearned && field < kLearned + 6))) { per = 1; plus = -32767; }
    refused_[i] = !there;
    int value = kUnknown;                                  // all bits set, or the lowest end of a scale that begins elsewhere than at 0 (-273 degrees, 6 V): no value
    const bool isSigned = field == sAlternator && kRow[i].page > kPetrol;            // its ends are no values then, and FFFF is a little below 0
    const bool none = isSigned ? raw == 0x7FFF || raw == 0x8000 : raw == (size == 1 ? 0xFFu : 0xFFFFu);
    if (there && !none && (raw || !(plus || field == kOutside || field == kNow || field == kWanted || field == sVolt10))) {      // no air and no voltage at all: no value either
        const double x = (isSigned ? (double)(int16_t)raw : (double)raw) * per + plus;
        value = (int)(x < 0 ? x - .5 : x + .5);
    }
    if (field == kOutside) outside_ = value;
    else if (field == kNow) boostNow_ = value;
    else if (field == kWanted) boostWant_ = value;
    else if (field == kExcited) excited_ = value > 100 ? (int)kUnknown : value;
    else if (field == kRawLoad) load_ = value;
    else if (field == kEngineOil) engineOil_ = value;
    else if (field == kOwnOil) ownOil_ = value > 205 ? (int)kUnknown : value;      // the end of its scale
    else if (field == sClutch) st_.v[sClutch] = value == 0 ? kClutchOpen : value == 1 || value == 2 ? kClutchSlips : value == 3 || value == 4 ? kClutchLocked : (int)kUnknown;
    else if (field >= sCylinder100 && field <= sCylinderLast) cylinder_[field - sCylinder100] = value;
    else if (field >= kLearned && field < kLearned + 6) learned_[field - kLearned] = value;
    else st_.v[field] = value;
}
void Control::valuesSum() {
    if (gearbox_ != 1) ownOil_ = st_.v[sClutch] = kUnknown;      // it has gone
    if (ownOil_ != kUnknown) engineOil_ = kUnknown;        // no longer asked for
    st_.v[sGearboxOil] = ownOil_ != kUnknown ? ownOil_ : engineOil_;
    st_.v[sBoost] = boostNow_ == kUnknown || outside_ == kUnknown ? kUnknown : boostNow_ - outside_;
    st_.v[sBoostWant] = boostWant_ == kUnknown || outside_ == kUnknown ? kUnknown : boostWant_ - outside_;
    // The same unit is on engines with four and with six cylinders. On four the last two stay 0 or are refused: they are shown only once there is something
    bool plain = false, learned = false;
    for (int i = 0; i < 6; ++i) {
        plain = plain || (cylinder_[i] != kUnknown && cylinder_[i]);
        learned = learned || (learned_[i] != kUnknown && learned_[i]);
    }
    const int* c = !plain && learned ? learned_ : cylinder_;
    six_ = six_ || (c[4] != kUnknown && c[4]) || (c[5] != kUnknown && c[5]);
    for (int i = 0; i < 6; ++i) st_.v[sCylinder100 + i] = i < 4 || six_ ? c[i] : (int)kUnknown;
    // An alternator that gives current is not without load: 0 is no value then (issue 3)
    const int load = excited_ != kUnknown ? excited_ : load_;
    st_.v[sLoad] = !load && st_.v[sAlternator] > 5 ? (int)kUnknown : load;
}
void Control::valuesTick(int page) {
    (void)sizeof(char[sizeof kRow / sizeof kRow[0] == kValues ? 1 : -1]);
    const uint32_t now = world_.now();
    if (page != valuesPage_ || now - valuesMs_ > (uint32_t)kFreshMs) valuesForget();      // what was shown long ago is not now
    valuesPage_ = page;
    valuesMs_ = mark(now);
    if (quietMs_ && now - quietMs_ < 1500) return;
    // The car of issue 3 kept every correction at 0: then the learned ones are asked for too, and shown if there are any. What says nothing is asked for less often
    bool told = true, some = false;
    for (int i = 0; i < kValues; ++i)
        if (kRow[i].field >= sCylinder100 && kRow[i].field <= sCylinderLast) {
            told = told && askedMs_[i];
            some = some || (cylinder_[kRow[i].field - sCylinder100] != kUnknown && cylinder_[kRow[i].field - sCylinder100]);
        }
    const bool gearbox = page == kPageGearbox && gearboxThere();
    const int rows = isDiesel(engine_->family) ? page : kPetrol + page;
    const uint32_t before = silentMs_;
    if (page != kPageGearbox) {
        std::vector<Listed> all;
        for (int i = 0; i < kValues; ++i) if (valueWanted(i, rows, gearbox, told, some)) all.push_back(Listed(kRow[i].id, valueSize(i)));
        brief_ = brief(toldMs_[kValues + page - kPageFilter], toldTimes_[kValues + page - kPageFilter]);
        group(page, all);
        brief_ = false;
        valuesMs_ = mark(world_.now());
        if (silentMs_ != before) { valuesForget(); quietMs_ = mark(world_.now()); return; }
        if (grouped_) {
            for (int i = 0; i < kValues; ++i) {
                if (!valueWanted(i, rows, gearbox, told, some)) continue;
                unsigned raw = 0;
                const bool there = listed(kRow[i].id, valueSize(i), raw);
                askedMs_[i] = mark(now);
                valueTake(i, there, raw);
            }
            valuesSum();
            return;
        }
    }
    int next = -1;
    double most = 1;
    for (int i = 0; i < kValues && most < 1e9; ++i) {
        if (!valueWanted(i, rows, gearbox, told, some)) continue;
        const int f = kRow[i].field, cylinder = f >= sCylinder100 && f <= sCylinderLast ? f - sCylinder100 : -1;
        const uint32_t every = later_[i] ? (later_[i] < 10 ? 1000 : 5000) : refused_[i] ? 30000 : cylinder > 3 && !six_ && askedMs_[i] ? 20000 : cylinder >= 0 && told && !some ? 10000 : kRow[i].every;
        const double late = askedMs_[i] ? (double)(now - askedMs_[i]) / every : 1e9;
        if (late >= most) { most = late; next = i; }
    }
    if (next < 0) return;
    const int field = kRow[next].field;
    askedMs_[next] = mark(now);
    unsigned raw = 0;
    brief_ = brief(toldMs_[next], toldTimes_[next]);
    const bool fromGearbox = field == kOwnOil || field == sClutch;
    const int other = otherOf(next);
    const bool useOther = other >= 0 && others_ >> other & 1;
    bool there = fromGearbox ? gearboxTells(kRow[next].id, raw) : listed(useOther ? kLaterDme[other].other : kRow[next].id, valueSize(next), raw);
    if (!there && code_ == 0x31 && other >= 0 && !useOther && isLateDme8(engine_->index) && listed(kLaterDme[other].other, valueSize(next), raw)) { there = true; others_ |= 1 << other; }
    later_[next] = there || !notNow(code_) ? 0 : later_[next] < 10 ? later_[next] + 1 : 10;
    brief_ = false;
    valuesMs_ = mark(world_.now());
    if (!there && silentMs_ != before && !fromGearbox) {                   // the unit has gone: nothing of this page is true any more
        valuesForget();
        quietMs_ = mark(world_.now());
        return;
    }
    valueTake(next, there, raw);
    valuesSum();
}

// ---- the page's wishes ----
void Control::press(const Want& w) {
    const int may = world_.now() - w.pressMs < (uint32_t)kFreshMs ? mayPress() : (int)kNotNow;      // not long after the press
    st_.v[sCode] = 0;
    switch (w.command) {
        case kTest:
            flapBack(kFine);
            test();
            break;
        case kFlapAuto: flapBack(kDone); break;
        case kFlapOpen:
        case kFlapClose: {
            const bool mhd = w.tune == kMhd && engine_ && !engine_->second && !isDiesel(engine_->family) && engine_->family >= kN55;
            if (may != kFine) { st_.v[sFlapWhy] = may; break; }
            if (engine_->flap == kNoFlap && !mhd) { st_.v[sFlapWhy] = kNotThisCar; break; }
            const int type = mhd ? (int)kMhdFlap : w.flapType == kElectric ? kElectric : kVacuum;
            if ((flap_.want != kCarDecides || flap_.owed) && flap_.type != type) flapBack(kFine);      // the other kind is let go first
            if (flap_.owed && flap_.type != type) break;   // it could not be: flapBack has said why
            const bool touched = flap_.touched;
            memset(&flap_, 0, sizeof flap_);
            flap_.type = type;
            flap_.want = w.command == kFlapOpen ? kHeldOpen : kHeldClosed;
            flap_.touched = touched;
            if (type != kMhdFlap) st_.v[sFlap] = kCarDecides;
            st_.v[sFlapWhy] = kWorking;
            break;
        }
        case kAllWheels:
        case kRearWheels:
            st_.v[sDriveWhy] = kWorking;
            world_.publish(st_);
            st_.v[sDriveWhy] = may == kFine ? driveSwitch(w.command == kAllWheels) : may;
            driveMs_ = 0;
            break;
        case kSound:                                       // on the flap's page
            st_.v[sFlapWhy] = kWorking;
            world_.publish(st_);
            st_.v[sFlapWhy] = may == kFine ? sound(w.value != 0) : may;
            break;
        case kBurnOff:
            st_.v[sBurnWhy] = kWorking;
            world_.publish(st_);
            st_.v[sBurnWhy] = may == kFine ? burnOff() : may;
            break;
        case kMap: case kBurbles: case kCooling:
            st_.v[sTuneWhy] = kWorking;
            world_.publish(st_);
            st_.v[sTuneWhy] = may != kFine ? may : w.command == kMap ? mapSwitch(w.value) : w.command == kBurbles ? burbles(w.value) :
                              cooling(w.value != 0);
            break;
    }
}
void Control::tick(const Want& w) {
    grouped_ = false;
    const uint32_t now = world_.now();
    const bool shown = w.page != kPageNone && fresh(w.ms, now);
    if (shown && w.tune != want_.tune) {                   // what another tune told is not this one's
        st_.v[sMap] = st_.v[sBurbles] = st_.v[sCooling] = kUnknown;
        st_.v[sTuneWhy] = kFine;
        switch_ = 0;
        tuneMs_ = 0;
    }
    const int seq = want_.seq;
    if (shown) want_ = w;
    if (shown || holding()) identify();
    if (shown && !started_) { started_ = true; st_.v[sDone] = w.seq; }      // a press from before this program is not for it
    else if (shown && w.seq != seq && w.seq != st_.v[sDone]) {
        press(w);
        st_.v[sDone] = w.seq;
    }
    flapTick();
    if (shown && engine_ && st_.v[sIndex]) {
        if (w.page == kPageDrive && due(driveMs_, 1500)) st_.v[sDrive] = driveState();
        if (w.page == kPageFlap && engine_->flap == kFlapPercent && due(soundMs_, 6000)) {
            const int v = number(kEngineUnit, 0x5FFD, 1);
            st_.v[sSound] = v == 0 ? 1 : v == 1 ? 0 : kUnknown;
        }
        if (w.page == kPageTune) tuneTick();
        if (w.page == kPageFilter && isDiesel(engine_->family)) filterTick();
        if (w.page >= kPageTurbo && w.page <= kPageGearbox && (isDiesel(engine_->family) || w.page == kPageGearbox || tellsPetrol(engine_->index))) valuesTick(w.page);
    }
}
void Control::stop() { if (holding() || flap_.owed) flapBack(kFine); }
}  // namespace control
