// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The program's logic against pretend cars. Every message goes through one place (Car::ask), which also checks what has to hold at all times.
#include "car.hpp"
#include "../src/who.hpp"

struct Run {
    Car& car;
    Control c;
    Want w;
    explicit Run(Car& k, int page = kPageMain) : car(k), c(k, k) { w.page = page; go(300); }
    void go(int ms) { for (const uint32_t end = car.t + ms; (int32_t)(end - car.t) > 0; car.t += car.t - w.ms > 30 ? 20 : 100) { w.ms = car.t; c.tick(w); car.publish(c.status()); } }      // as main.cpp
    int press(int command, int value = 0) { ++w.seq; w.command = command; w.value = value; w.pressMs = w.ms = car.t; c.tick(w); return c.status().v[sDone] == w.seq; }
    int v(int f) const { return c.status().v[f]; }
};
static void forms() {
    int code;
    const uint8_t* p; size_t n;
    CHECK(tunnelQuestion(0x12, hex("22 F1 50")) == hex("63 F0 31 01 0F 0B 12 00 03 22 F1 50"));
    Bytes a = hex("F0 63 71 01 0F 0B 12 00 06 62 F1 50 0F 1D 22");
    CHECK(tunnelAnswer(0x12, &a[0], a.size(), p, n, code) && !code && n == 6 && match(hex("22 F1 50"), p, n, code) == kPositive);
    CHECK(match(hex("22 F1 51"), p, n, code) == kOther && !tunnelAnswer(0x29, &a[0], a.size(), p, n, code));
    CHECK(!tunnelAnswer(0x12, &a[0], a.size() - 1, p, n, code));
    a = hex("F0 63 7F 31 25");
    CHECK(tunnelAnswer(0x12, &a[0], 5, p, n, code) && code == 0x25);
    a = hex("7F 22 78"); CHECK(match(hex("22 F1 50"), &a[0], 3, code) == kPending);
    a = hex("7F 22 31"); CHECK(match(hex("22 F1 50"), &a[0], 3, code) == kNegative && code == 0x31);
    a = hex("7F 2E 31"); CHECK(match(hex("22 F1 50"), &a[0], 3, code) == kOther);
    CHECK(ethernetQuestion(0x12, hex("22 F1 50")) == hex("00 00 00 05 00 01 F4 12 22 F1 50"));
    Bytes in = hex("00 00 00 05 00 02 F4 12 22 F1 50 00 00 00 05 00 01 12 F4 7F 22"), out;
    CHECK(ethernetNext(0x12, in, out) == 0 && ethernetNext(0x12, in, out) == -1);
    in.push_back(0x31);
    CHECK(ethernetNext(0x12, in, out) == 1 && out == hex("7F 22 31") && in.empty());
    in = hex("48 54 54 50 2F 31"); CHECK(ethernetNext(0x12, in, out) == -2);
}
static void gate() {
    static const char* const no[] = {"", "22", "22 F1 90", "22 F1 01", "10 03", "11 01", "14 FF FF FF", "27 01", "31 01 0F 0B", "34 00", "3D 14", "2E F1 90 00",
        "2E DB E1 01", "2F 60 FD 03 00 00", "2F 60 FD 03 27 10", "2F 60 FD 03 03 E8 0A FF", "2F 60 FD 03 19 9A", "2F 60 FD 03 19 9A 0B FF", "2F 60 C1 03 FF 02 0A",
        "2F 60 C1 03 FF 01 FF", "2F 01 04", "2F 02 03", "2F 04 00", "2E 69 4A 01 B4", "2E 69 45 05 B3", "2E 69 45 01 00", "2E 5F FD 02", "3E 14 60 03 80 06 02 04 01",
        "3E 14 60 03 80 07 02 00 01", "3E 14 60 03 80 06 03 00 01 00", "23 14 80 7F FE 4F 10", "23 14 80 7F FF 40 40", "2C 02 F3 01 24 80 00 00 00 00 FF", "2C 01 F3 01 44 BE 01 02",
        "01 04", "85 02", "28 03 01", "3E 80", "3E 00"};
    for (size_t i = 0; i < sizeof no / sizeof *no; ++i) { if (mayAsk(0x12, hex(no[i]))) printf("let through: %s\n", no[i]); CHECK(!mayAsk(0x12, hex(no[i]))); }
    CHECK(!mayAsk(0x29, hex("2E DB E1 02")) && !mayAsk(0x19, hex("2E DB E1 00")) && mayAsk(0x29, hex("2E DB E1 00")));
    CHECK(!mayAsk(0x40, hex("22 F1 50")) && !mayAsk(0x13, hex("2F 01 00")) && !mayAsk(0x18, hex("2F 60 FD 00")));
    // every message of three or four bytes that is a command and gets through, counted: a wider gate shows here
    static const int units[] = {0x10, 0x12, 0x13, 0x18, 0x19, 0x29, 0x40}, last[] = {0, 1, 2, 3, 4, 5, 0x7F, 0xFF};
    int through = 0;
    Bytes q3(3), q4(4);
    for (int u = 0; u < 7; ++u)
        for (int s = 0; s < 256; ++s) {
            if (s == 0x22 || s == 1 || s == 0x23 || s == 0x2C) continue;
            const bool all = s == 0x2E || s == 0x2F;      // the two services used here: every number; the others: every first byte
            for (int x = 0; x < 65536; x += all ? 1 : 85) {
                q3[0] = q4[0] = s; q3[1] = q4[1] = x >> 8; q3[2] = q4[2] = x;
                through += mayAsk(units[u], q3);
                for (int y = 0; y < 8; ++y) { q4[3] = last[y]; through += mayAsk(units[u], q4); }
            }
        }
    CHECK(through == 4 + 3 + 2 + 2 * 2 + 2 + 2);      // MHD, flap back on two units, sound, xDrive
}
static std::string burn7() { return "12:2E5FB4040605" + std::string(84, '0') + "4E20" + std::string(100, '0'); }
static void burnGate() {                                     // no byte of it may be another one
    Bytes a(100, 0), b(90, 0x11);
    a[0] = b[0] = 0x2E; a[1] = b[1] = 0x5F; a[2] = b[2] = 0xB4;
    a[3] = 4; a[4] = 6; a[5] = 5; a[48] = b[46] = 0x4E; a[49] = b[47] = 0x20;
    b[66] = b[67] = b[68] = b[69] = 0;
    CHECK(mayAsk(0x12, a) && mayAsk(0x12, b) && isCommand(a) && !isGiveBack(a));
    CHECK(!mayAsk(0x13, a) && !mayAsk(0x29, b) && !mayAsk(0x18, a) && !mayAsk(0x12, hex("2E 5F B4")) && !mayAsk(0x12, hex("2E 5F B4 04 06 05")));
    for (size_t i = 0; i < 100; ++i) for (int d = 1; d < 256; ++d) { Bytes x = a; x[i] ^= d; CHECK(!mayAsk(0x12, x)); }
    static const int fixed[] = {0, 1, 2, 46, 47, 66, 67, 68, 69};
    for (size_t i = 0; i < 9; ++i) for (int d = 1; d < 256; ++d) { Bytes x = b; x[fixed[i]] ^= d; CHECK(!mayAsk(0x12, x)); }
    for (size_t n = 0; n < 300; ++n) { Bytes x = a, y = b; x.resize(n); y.resize(n); CHECK(mayAsk(0x12, x) == (n == 100) && mayAsk(0x12, y) == (n >= 74 && n <= 200)); }
}
static void burnOffs(uint32_t index, bool plain) {
    const bool is8 = engineOf(index)->family == kDde8;
    Car c = passed(index); c.plain = plain; filterValues(c);
    if (!plain) { c.general = false; c.did[0x5955] = hex("06 40"); c.did[0x4C14] = hex("00 00"); }
    std::string want = burn7();
    if (is8) { Bytes q = hex("2E 5F B4"); q.insert(q.end(), c.did[0x5FB4].begin(), c.did[0x5FB4].end()); q[46] = 0x4E; q[47] = 0x20; q[66] = q[67] = q[68] = q[69] = 0; want = text(0x12, q); }
    { Car k = c; Run r(k, kPageFilter); r.go(3000); CHECK(r.v(sFilter) == kFilterNormal && k.commands.empty());
      r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kDone && k.commands.size() == 1 && k.commands[0] == want);
      r.go(3000); CHECK(r.v(sFilter) == kFilterAskedFor && r.v(sSoot10) == 250);
      r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kAlready && k.commands.size() == 1);                     // never twice
      k.did[0x467E] = hex("00 00 00 02"); k.did[0x44BB] = hex("00"); k.did[0x44EF] = hex("52 08"); r.go(3000); CHECK(r.v(sFilter) == kFilterBurning);
      r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kAlready && k.commands.size() == 1);
      k.did[0x467E] = hex("00 00 00 00"); k.did[0x44BF] = hex("00 00 00 64"); k.did[0x44BC] = hex("00 01"); r.go(8000); CHECK(r.v(sFilter) == kFilterDone); }
    { Car k = c; k.did[0x44BB] = hex("05"); Run r(k, kPageFilter); r.go(3000); CHECK(r.v(sFilter) == kFilterAskedFor); k.did[0x44BB] = hex("07"); r.go(16000); CHECK(r.v(sFilter) == kFilterNormal); }      // the unit's own wish
    { Car k = c; k.did[0x44C2] = hex("01"); Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kLocked && k.commands.empty()); }
    { Car k = c; if (plain) k.kmh = 3; else k.did[0x4C14] = hex("00 05"); Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kMoving && k.commands.empty()); }
    { Car k = c; k.general = false; k.did.erase(0x4C14); Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kStateUnknown && k.commands.empty()); }
    static const unsigned needed[] = {0x467E, 0x44BB, 0x44C2, 0x44BC};
    for (int i = 0; i < 4; ++i) { Car k = c; k.did.erase(needed[i]); Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kStateUnknown && k.commands.empty()); }
    { Car k = c; k.nrc = 0x22; Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kNotNow && k.commands.size() == 1); k.nrc = 0x7F; r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kRefused && r.v(sCode) == 0x7F && k.commands.size() == 2); }
    { Car k = c; k.writesWork = false; Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kNotConfirmed && k.commands.size() == 1); }
    { Car k = c; k.loseWriteAnswer = true; Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kDone && k.commands.size() == 1); }      // no answer, but the unit has done it
    { Car k = c; k.saved = false; Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kTestFirst && k.commands.empty()); }
    { Car k = c; Run r(k, kPageFilter); k.silentAfter = 0; r.press(kBurnOff); CHECK(r.v(sBurnWhy) != kDone && k.commands.empty()); }
    { Car k = c; Run r(k, kPageFilter); k.wayNow = kNoWay; r.go(300); r.press(kBurnOff); CHECK(r.v(sBurnWhy) != kDone && k.commands.empty()); }
    if (!is8) return;
    { Car k = c; k.did[0x44B8] = hex("00 81"); Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kStateUnknown && k.commands.empty()); }      // the record is another one than we know
    { Car k = c; k.did[0x5FB4].resize(60); Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kStateUnknown && k.commands.empty()); }
    { Car k = c; k.did.erase(0x5FB4); Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kStateUnknown && k.commands.empty()); }
}
static void burnOffTests() {
    burnGate();
    burnOffs(0x0F1740, true); burnOffs(0x0F1F90, false); burnOffs(0x0F10A0, true); burnOffs(0x0F1FF0, true); burnOffs(0x0F1FE8, true);
    static const uint32_t petrol[] = {0x0F13F0, 0x0F1D22, 0x0F1A20, 0x0F13E0};
    for (int i = 0; i < 4; ++i) { Car k = passed(petrol[i]); filterValues(k); Run r(k, kPageFilter); r.press(kBurnOff); CHECK(r.v(sBurnWhy) == kNotThisCar && k.commands.empty()); }
}
static void files() {
    Want w, x;
    w.ms = 4000000000u; w.pressMs = 3999999999u; w.page = kPageTune; w.seq = 7; w.command = kMap; w.value = 3; w.tune = kBm3;
    CHECK(put(w) && get(x) && x.ms == w.ms && x.pressMs == w.pressMs && x.page == w.page && x.seq == 7 && x.command == kMap && x.value == 3 && x.tune == kBm3);
    Status s, r;
    s.ms = 5; s.v[sSoot10] = 123; s.v[sPressure] = -7;
    CHECK(put(s) && get(r) && r.v[sSoot10] == 123 && r.v[sPressure] == -7 && r.v[sMap] == kUnknown);
    char b[720]; int fd = open(kStatusFile, O_RDONLY); const int n = read(fd, b, sizeof b); close(fd);
    for (int cut = 0; cut < n; ++cut) { fd = open(kStatusFile, O_WRONLY | O_TRUNC); CHECK(write(fd, b, cut) == cut); close(fd); CHECK(!get(r)); }
    b[20] ^= 1; fd = open(kStatusFile, O_WRONLY | O_TRUNC); CHECK(write(fd, b, n) == n); close(fd); CHECK(!get(r));
    unlink(kStatusFile); unlink(kWantFile);
    CHECK(!get(r) && !get(x));
}
static void connection() {
    { Car k(0x0F1D22); Run r(k, kPageTest);
      CHECK(r.v(sEngine) == kB48 && !r.v(sPassed));
      r.press(kFlapOpen); r.go(2000); CHECK(k.commands.empty() && r.v(sFlapWhy) == kTestFirst);
      r.press(kMap, 1); CHECK(k.commands.empty() && r.v(sTuneWhy) == kTestFirst);
      r.press(kRearWheels); CHECK(k.commands.empty() && r.v(sDriveWhy) == kTestFirst);
      r.press(kTest);
      CHECK(r.v(sTest) == kPassed && k.saved && k.savedIndex == 0x0F1D22 && k.commands.empty() && r.v(sStepBrakes) == kStepSilent);
      r.press(kFlapOpen); r.go(500); CHECK(r.v(sFlap) == kHeldOpen); }
    { Car k(0x0F1D22); k.wrongEcho = 3; Run r(k, kPageTest); r.press(kTest); CHECK(r.v(sTest) == kFailed && !k.saved && r.v(sStepRepeat) == kStepWrong); }
    { Car k(0x0F9999); Run r(k, kPageTest); r.press(kTest); CHECK(r.v(sTest) == kFailed && !k.saved && r.v(sStepEngine) == kStepWrong); }
    { Car k(0x0F1D22); k.silentAfter = 0; Run r(k, kPageTest); r.press(kTest); CHECK(r.v(sTest) == kFailed && !k.saved && r.v(sStepEngine) == kStepSilent); }
    { Car k(0x0F1D22); k.general = false; Run r(k, kPageTest); r.press(kTest); CHECK(r.v(sTest) == kFailed && !k.saved && r.v(sStepSpeed) == kStepWrong); }
    { Car k(0x0F1D22); k.general = false; k.did[0x4807] = hex("0C 80"); k.did[0x4AB1] = hex("00 00"); Run r(k, kPageTest); r.press(kTest); CHECK(r.v(sTest) == kPassed); }
    { Car k(0x0F1D22); k.wayNow = kNoWay; Run r(k, kPageTest); r.press(kTest); CHECK(r.v(sTest) == kFailed && !k.saved); r.press(kFlapOpen); CHECK(r.v(sFlapWhy) == kNoConnection); }
    // passed once, but a later test fails: that one counts, also when the car answers again and for the next program
    { Car k = passed(0x0F1D22); Run r(k, kPageTest); CHECK(r.v(sPassed)); k.silentAfter = 0; r.press(kTest); CHECK(r.v(sTest) == kFailed && !k.saved); k.silentAfter = -1; r.go(8000);
      CHECK(r.v(sIndex) == 0x0F1D22 && r.v(sTest) == kFailed && !r.v(sPassed)); r.press(kFlapOpen); CHECK(k.commands.empty() && r.v(sFlapWhy) == kTestFirst); }
    { Car k = passed(0x0F1D22); Run r(k, kPageTest); k.wrongEcho = 3; r.press(kTest); CHECK(r.v(sTest) == kFailed); Run n(k); CHECK(!n.v(sPassed)); n.press(kTest); CHECK(n.v(sPassed) && k.saved); }
    { Car k = passed(0x0F1D22); k.savedIndex = 0x0F13F0; Run r(k); CHECK(!r.v(sPassed)); }           // the unit was put into another car
    { Car k = passed(0x0F1D22); k.wayNow = kByEthernet; Run r(k); CHECK(!r.v(sPassed)); }
    { Car k = passed(0x0F1D22); Run r(k); CHECK(r.v(sPassed)); r.press(kFlapClose); r.go(500); k.wayNow = kConnecting; r.go(300); k.wayNow = kByMost; r.go(300); CHECK(r.v(sPassed)); }
    { Car k = passed(0x0F1D22); Run r(k, kPageFlap); r.press(kFlapOpen); r.go(500); CHECK(r.v(sFlap) == kHeldOpen); k.wayNow = kByEthernet; r.go(15000);     // the test does not count for the other way
      CHECK(!r.v(sPassed) && r.v(sFlap) == kCarDecides && k.count("12:2F60FD0303E8") == 1 && k.commands.back() == "12:2F60FD00"); }
    { Car k = passed(0x0F1D22); Want w; w.page = kPageFlap; w.seq = 9; w.command = kFlapOpen; w.ms = w.pressMs = k.t; Control c(k, k); c.tick(w); CHECK(!c.holding()); }   // pressed before it ran
    { Car k = passed(0x0F1D22); Run r(k); ++r.w.seq; r.w.command = kFlapOpen; r.w.pressMs = k.t - 3500; r.go(200); CHECK(!r.c.holding() && r.v(sFlapWhy) == kNotNow); }
}
static void flap() {
    struct { uint32_t index; int type; const char *open, *close, *back; } k[] = {
        {0x0F1D22, kVacuum, "12:2F60FD0303E8", "12:2F60FD032328", "12:2F60FD00"}, {0x0F2429, kElectric, "12:2F60FD0303E8", "12:2F60FD032328", "12:2F60FD00"},
        {0x0F1EA0, kVacuum, "12:2F60FD03199A0AFF", "12:2F60FD03E6660AFF", "12:2F60FD00"}, {0x0F1910, kElectric, "12:2F60FD03199A0AFF", "12:2F60FD03E6660AFF", "12:2F60FD00"},
        {0x0F1910, kVacuum, "12:2F60C103FF000AFF", "12:2F60C103FF010AFF", "12:2F60C100"}, {0x0F13F0, kVacuum, "12:2F60C103FF000A", "12:2F60C103FF010A", "12:2F60C100"},
        {0x0F13F0, kElectric, "12:2F60C103FF000A", "12:2F60C103FF010A", "12:2F60C100"}};
    for (size_t i = 0; i < sizeof k / sizeof *k; ++i) {
        Car c = passed(k[i].index); Run r(c, kPageFlap); r.w.flapType = k[i].type;
        r.press(kFlapOpen); r.go(30000);
        CHECK(r.v(sFlap) == kHeldOpen && c.count(k[i].open) == 3 && c.commands.size() == 3);           // again every 12 s
        r.press(kFlapClose); r.go(1000); CHECK(r.v(sFlap) == kHeldClosed && c.count(k[i].close) == 1);
        r.press(kFlapAuto); CHECK(r.v(sFlap) == kCarDecides && c.commands.back() == k[i].back && !r.c.holding());
        const size_t n = c.commands.size(); r.go(30000); CHECK(c.commands.size() == n);
    }
    { Car c = passed(0x0F1D22); Run r(c, kPageFlap); r.press(kFlapClose); r.go(1000);
      c.turns = 4200; r.go(700); CHECK(r.v(sFlap) == kCarDecides && r.v(sFlapWhy) == kPaused && c.commands.back() == "12:2F60FD00");
      c.turns = 3800; r.go(20000); CHECK(r.v(sFlap) == kCarDecides); c.turns = 3000; r.go(800); CHECK(r.v(sFlap) == kHeldClosed);
      c.turns = 0; r.go(7000); CHECK(!r.c.holding() && r.v(sFlapWhy) == kEngineOff && c.commands.back() == "12:2F60FD00"); }
    { Car c = passed(0x0F1D22); Run r(c, kPageFlap); r.press(kFlapOpen); r.go(1000); c.turns = 6000; r.go(20000); CHECK(r.v(sFlap) == kHeldOpen); r.c.stop(); CHECK(c.commands.back() == "12:2F60FD00"); }
    { Car c = passed(0x0F1D22); Run r(c, kPageFlap); r.press(kFlapOpen); r.go(1000); r.w.page = kPageNone; r.go(30000); CHECK(r.v(sFlap) == kHeldOpen && c.count("12:2F60FD0303E8") == 3); }   // page left: still held
    { Car c = passed(0x0F1D22); c.turns = 0; Run r(c, kPageFlap); r.press(kFlapOpen); r.go(2000); CHECK(c.commands.empty() && r.v(sFlapWhy) == kEngineOff); }
    { Car c = passed(0x0F1D22); c.nrc = 0x31; Run r(c, kPageFlap); r.press(kFlapOpen); r.go(20000); CHECK(!r.c.holding() && r.v(sFlapWhy) == kRefused && r.v(sCode) == 0x31 && c.count("12:2F60FD0303E8") == 1); }
    { Car c = passed(0x0F1D22); c.nrc = 0x22; Run r(c, kPageFlap); r.press(kFlapOpen); r.go(20000); CHECK(r.c.holding() && r.v(sFlapWhy) == kNotNow && r.v(sFlap) == kCarDecides);
      const int tries = c.count("12:2F60FD0303E8"); CHECK(tries >= 4 && tries <= 5); r.go(60000); CHECK(!r.c.holding()); }
    { Car c = passed(0x0F1D22); Run r(c, kPageFlap); r.press(kFlapOpen); r.go(1000); c.silentAfter = 0; r.go(20000); CHECK(!r.c.holding() && r.v(sFlapWhy) == kNoAnswer); }
    { Car c = passed(0x0F1740); Run r(c, kPageFlap); r.press(kFlapOpen); r.go(2000); CHECK(c.commands.empty() && r.v(sFlapWhy) == kNotThisCar); }
    { Car c = passed(0x0F1A10); c.others[kEngineUnit2] = 0x0F1A10; Run r(c, kPageFlap); r.press(kFlapOpen); r.go(1000); CHECK(r.v(sFlap) == kHeldOpen && c.count("13:2F60C103FF000AFF") == 1); r.press(kFlapAuto); CHECK(c.count("13:2F60C100") == 1); }
    { Car c = passed(0x0F1A10); Run r(c, kPageFlap); r.press(kFlapOpen); r.go(3000); CHECK(r.v(sFlap) == kCarDecides && !r.c.holding() && c.count("12:2F60C100") >= 1); }     // only one bank takes it
    { Car c = passed(0x0F13F0); Run r(c, kPageFlap); r.w.tune = kMhd; r.press(kFlapClose); r.go(30000); CHECK(c.count("12:2F0202") == 1 && c.commands.size() == 1 && c.owed); r.press(kFlapAuto); CHECK(c.commands.back() == "12:2F0200" && !c.owed); }
    // above 4000 rpm it is given back whatever the units said last: only the second one refused, or the last command was refused
    { Car c = passed(0x0F1A10); c.others[kEngineUnit2] = 0x0F1A10; c.secondNotNow = 1; Run r(c, kPageFlap); r.press(kFlapClose); r.go(1000); CHECK(c.commands.size() == 2); c.turns = 5000; r.go(600);
      CHECK(c.commands.size() == 4 && c.count("12:2F60C100") == 1 && c.count("13:2F60C100") == 1 && r.v(sFlap) == kCarDecides && r.v(sFlapWhy) == kPaused); r.go(8000); CHECK(c.commands.size() == 4); }
    { Car c = passed(0x0F1D22); Run r(c, kPageFlap); r.press(kFlapClose); r.go(11500); c.nrc = 0x22; r.go(1500); c.turns = 5000; r.go(3000); int n = c.count("12:2F60FD00"); CHECK(n >= 2 && n <= 4);
      c.nrc = 0; r.go(2000); CHECK(c.count("12:2F60FD00") == n + 1 && r.v(sFlap) == kCarDecides); c.turns = 3000; r.go(1000); CHECK(r.v(sFlap) == kHeldClosed); }
    { Car c = passed(0x0F1D22); Run r(c, kPageFlap); r.press(kFlapClose); r.go(1000); c.nrc = 0x22; c.turns = 5000; r.go(1000); CHECK(r.v(sFlap) == kHeldClosed); r.go(30000); CHECK(r.v(sFlap) == kCarDecides);      // forgotten after 20 s
      const int n = c.count("12:2F60FD00"); CHECK(n <= 21); r.go(20000); CHECK(c.count("12:2F60FD00") == n); }
    // MHD's own: "not now" is asked again every 5 s, not all the time
    { Car c = passed(0x0F13F0); c.nrc = 0x22; Run r(c, kPageFlap); r.w.tune = kMhd; r.press(kFlapClose); r.go(50000); CHECK(c.count("12:2F0202") >= 9 && c.count("12:2F0202") <= 11 && r.v(sFlapWhy) == kNotNow);
      r.press(kFlapAuto); c.nrc = 0; r.go(6000); CHECK(c.commands.back() == "12:2F0200" && !c.owed && !r.c.holding()); }
    // it does not lapse: what could not be given back stays on the page and is given back as soon as the car answers
    { Car c = passed(0x0F13F0); Run r(c, kPageFlap); r.w.tune = kMhd; r.press(kFlapClose); r.go(1000); c.wayNow = kNoWay; r.go(15000);
      CHECK(r.v(sFlap) == kHeldClosed && r.v(sFlapWhy) == kNoConnection && r.c.holding() && c.owed && !c.count("12:2F0200"));
      c.wayNow = kByMost; r.go(6000); CHECK(r.v(sFlap) == kCarDecides && !r.c.holding() && !c.owed && c.count("12:2F0200") == 1); r.go(20000); CHECK(c.commands.size() == 2); }
    { Car c = passed(0x0F13F0); Run r(c, kPageFlap); r.w.tune = kMhd; r.press(kFlapClose); r.go(1000); c.wayNow = kNoWay; r.go(15000); r.w.page = kPageNone; r.go(130000); CHECK(!r.c.holding() && c.owed);      // the program may end ...
      c.wayNow = kByMost; Run n(c, kPageMain); n.go(1000); CHECK(c.commands.back() == "12:2F0200" && c.count("12:2F0200") == 1 && !c.owed && !n.c.holding()); }                                      // ... and the next one does it
    // the page never says "the car decides" while MHD's command may still count: after a new start, and from open to closed
    { Car c = passed(0x0F13F0); c.owed = kHeldOpen; c.wayNow = kNoWay; Run r(c, kPageFlap); r.go(9000); CHECK(r.v(sFlap) == kHeldOpen); c.wayNow = kByMost; r.go(6000); CHECK(r.v(sFlap) == kCarDecides && !c.owed); }
    { Car c = passed(0x0F13F0); Run r(c, kPageFlap); r.w.tune = kMhd; r.press(kFlapOpen); r.go(1000); CHECK(r.v(sFlap) == kHeldOpen && c.owed == kHeldOpen); c.nrc = 0x22; r.press(kFlapClose); r.go(20000);
      CHECK(r.v(sFlap) == kHeldOpen && r.v(sFlapWhy) == kNotNow && c.owed == kHeldOpen); c.nrc = 0; r.go(6000); CHECK(r.v(sFlap) == kHeldClosed && c.owed == kHeldClosed); }
    // the first command had no answer: it may have arrived
    { Car c = passed(0x0F13F0); Run r(c, kPageFlap); r.w.tune = kMhd; r.go(500); c.silentAfter = 1; r.press(kFlapClose); r.go(3000); CHECK(c.count("12:2F0202") == 1 && r.v(sFlap) == kHeldClosed && r.v(sFlapWhy) == kNoAnswer);
      c.silentAfter = -1; r.go(8000); CHECK(r.v(sFlap) == kCarDecides && !c.owed && c.commands.back() == "12:2F0200"); }
    // a second engine unit that says "not now" to the giving back is asked again, whatever the first one said
    { Car c = passed(0x0F1A10); c.others[kEngineUnit2] = 0x0F1A10; Run r(c, kPageFlap); r.press(kFlapClose); r.go(1000); c.nrc = 0x31; c.secondNotNow = 2; c.turns = 5000; r.go(5000); CHECK(c.count("13:2F60C100") >= 4);
      CHECK(r.v(sFlap) == kHeldClosed); }
    { Car c = passed(0x0F13F0); c.owed = kHeldClosed; c.nrc = 0x31; Run r(c, kPageMain); r.go(20000); CHECK(c.commands.size() == 1 && !c.owed); }                                                      // refused: there is nothing to give back
    { Car c = passed(0x0F13F0); Run r(c, kPageFlap); r.w.tune = kMhd; r.press(kFlapClose); r.go(1000); c.wayNow = kNoWay; r.go(15000); r.w.tune = kNoTune; r.press(kFlapOpen); c.wayNow = kByMost; r.go(8000);
      CHECK(c.commands.size() == 2 && c.commands.back() == "12:2F0200" && !c.owed); }                                                                                                        // no other kind on top of it
}
static void drive() {
    { Car c = xdrive(); Run r(c, kPageDrive); CHECK(r.v(sDrive) == kDriveAll); r.press(kRearWheels); CHECK(r.v(sDriveWhy) == kDone && c.commands.size() == 1 && c.commands[0] == "29:2EDBE100"); r.go(3000);
      CHECK(r.v(sDrive) == kDriveRear); r.press(kRearWheels); CHECK(r.v(sDriveWhy) == kAlready); r.press(kAllWheels); CHECK(r.v(sDriveWhy) == kDone && c.commands.size() == 2 && c.awd == 1); }
    struct { int Car::*field; int value, why; } k[] = {{&Car::kmh, 1, kMoving}, {&Car::park, 4, kNotInPark}, {&Car::park, 0, kStateUnknown}, {&Car::turns, 0, kEngineOff}, {&Car::turns, 2500, kEngineFast},
        {&Car::caseState, 3, kCaseWorn}, {&Car::caseState, 1, kCaseBusy}, {&Car::caseFlags, 0x40, kCaseBusy}, {&Car::qualifier, 0x61, kStateUnknown}, {&Car::qualifier, 0xFF, kStateUnknown}, {&Car::qualifier, 0xE0, kEngineOff}};
    for (size_t i = 0; i < sizeof k / sizeof *k; ++i) {
        Car c = xdrive(); c.*k[i].field = k[i].value; Run r(c, kPageDrive); r.press(kRearWheels);
        if (r.v(sDriveWhy) != k[i].why) printf("case %d: %d\n", (int)i, r.v(sDriveWhy));
        CHECK(c.commands.empty() && r.v(sDriveWhy) == k[i].why);
    }
    { Car c = xdrive(); c.others[kTransferCase] = 0x0F1111; Run r(c, kPageDrive); r.press(kRearWheels); CHECK(c.commands.empty() && r.v(sDriveWhy) == kNotThisCar); }
    { Car c = passed(0x0F13F0); Run r(c, kPageDrive); r.press(kRearWheels); CHECK(c.commands.empty() && r.v(sDriveWhy) == kNotThisCar); }     // rear-wheel drive car
    { Car c = xdrive(); c.obeyDrive = false; Run r(c, kPageDrive); r.press(kRearWheels); CHECK(c.commands.size() == 1 && r.v(sDriveWhy) == kNotConfirmed); }
    { Car c = xdrive(); c.loseWriteAnswer = true; Run r(c, kPageDrive); r.press(kRearWheels); CHECK(c.commands.size() == 1 && r.v(sDriveWhy) == kDone); }
    { Car c = xdrive(); c.nrc = 0x22; Run r(c, kPageDrive); r.press(kRearWheels); CHECK(c.commands.size() == 1 && r.v(sDriveWhy) == kNotNow); }
    { Car c = xdrive(); c.awd = 0; c.qualifier = 0x28; c.caseState = 3; Run r(c, kPageDrive); r.press(kAllWheels); CHECK(r.v(sDriveWhy) == kDone); }     // back to four wheels always goes
}
static void marker(Car& c, const char* rom, uint32_t at, int map) {
    c.marker.assign(255, 0); const std::string m = std::string("BM3_x#") + rom + "ABC12"; memcpy(&c.marker[0], m.data(), m.size()); c.bm3At = at; c.bm3Map = map;
}
static void tunes() {
    { Car c = passed(0x0F13F0); Run r(c, kPageTune); r.w.tune = kMhd; r.press(kMap, 3); CHECK(r.v(sTuneWhy) == kDone && r.v(sMap) == 3 && c.commands[0] == "12:2F0102"); r.press(kMap, 5); CHECK(r.v(sTuneWhy) == kNotThisCar && c.commands.size() == 1);
      r.press(kCooling, 1); CHECK(r.v(sCooling) == 1 && c.commands.back() == "12:2F0301"); r.press(kBurbles, 2); CHECK(r.v(sTuneWhy) == kNotThisCar && c.commands.size() == 2);
      c.kmh = 30; r.press(kMap, 1); CHECK(r.v(sTuneWhy) == kMoving && c.commands.size() == 2); r.w.tune = kNoTune; r.go(200); CHECK(r.v(sMap) == kUnknown); r.press(kMap, 1); CHECK(c.commands.size() == 2); }
    { Car c = passed(0x0F13F0); c.nrc = 0x31; Run r(c, kPageTune); r.w.tune = kMhd; r.press(kMap, 2); CHECK(r.v(sTuneWhy) == kRefused && c.commands.size() == 1 && r.v(sMap) == kUnknown); }
    { Car c = passed(0x0F1D22); Run r(c, kPageTune); r.w.tune = kMgFlasher; r.press(kMap, 5); CHECK(r.v(sMap) == 5 && c.commands[0] == "12:2E694504B2"); r.press(kBurbles, 5); CHECK(c.commands.back() == "12:2E694605B4"); r.press(kCooling, 1); CHECK(c.commands.back() == "12:2E694701B1");
      c.nrc = 0x21; r.press(kMap, 1); CHECK(c.count("12:2E694500AE") == 10 && r.v(sTuneWhy) == kNotNow); c.nrc = 0x69; r.press(kMap, 1); CHECK(c.count("12:2E694500AE") == 11 && r.v(sTuneWhy) == kNotConfirmed && r.v(sMap) == kUnknown); }
    { Car c = passed(0x0F1D22); marker(c, "F4C9L8J04", 0x60038006, 0); Run r(c, kPageTune); r.w.tune = kBm3; r.go(500); CHECK(r.v(sMap) == 1); r.press(kMap, 3); CHECK(r.v(sTuneWhy) == kDone && r.v(sMap) == 3 && c.commands.size() == 1 && c.commands[0] == "12:3E1460038006020201"); r.press(kMap, 3); CHECK(r.v(sTuneWhy) == kAlready && c.commands.size() == 1);
      c.writesWork = false; r.press(kMap, 1); CHECK(r.v(sTuneWhy) == kNotConfirmed); }
    { Car c = passed(0x0F1D22); marker(c, "F4C9L8J05", 0x50038006, 2); Run r(c, kPageTune); r.w.tune = kBm3; r.press(kMap, 1); CHECK(r.v(sMap) == 1 && c.commands[0] == "12:3E1450038006020001"); }
    { Car c = passed(0x0F1D22); marker(c, "F4C9ZZZ05", 0x50038006, 2); Run r(c, kPageTune); r.w.tune = kBm3; r.press(kMap, 1); CHECK(c.commands.empty() && r.v(sTuneWhy) == kWrongRom); }
    { Car c = passed(0x0F1D22); marker(c, "F4C9L8J05", 0x50038006, 0x7F); Run r(c, kPageTune); r.w.tune = kBm3; r.press(kMap, 1); CHECK(c.commands.empty() && r.v(sTuneWhy) == kWrongRom); }
    { Car c = passed(0x0F1D22); Run r(c, kPageTune); r.w.tune = kBm3; r.press(kMap, 1); CHECK(c.commands.empty()); }
    { Car c = passed(0x0F13F0); marker(c, "F4C9L8J05", 0x50038006, 0); Run r(c, kPageTune); r.w.tune = kBm3; r.press(kMap, 2); CHECK(c.commands.empty() && r.v(sTuneWhy) == kNotThisCar); }
    { Car c = passed(0x0F1740); Run r(c, kPageTune); r.w.tune = kMhd; r.press(kMap, 2); r.press(kCooling, 0); r.press(kSound, 0); CHECK(c.commands.empty()); }
    { Car c = passed(0x0F1D22); c.did[0x5FFD] = hex("00"); Run r(c, kPageFlap); r.go(200); CHECK(r.v(sSound) == 1); r.press(kSound, 0); CHECK(r.v(sSound) == 0 && r.v(sFlapWhy) == kDone && c.commands[0] == "12:2E5FFD01"); r.press(kSound, 0); CHECK(r.v(sFlapWhy) == kAlready); }
}
static void diesel(bool plain) {
    Car c(0x0F1740); c.plain = plain; c.general = false; c.did[0x5955] = hex("06 40"); c.did[0x4C14] = hex("00 00");
    c.did[0x467E] = hex("00 00 00 00"); c.did[0x44BE] = hex("06 66"); c.did[0x44EF] = hex("1F 40"); c.did[0x44F8] = hex("59 68"); c.did[0x44BF] = hex("00 06 1A 80"); c.did[0x44C7] = hex("01 90"); c.did[0x44B8] = hex("00 7B"); c.did[0x44C2] = hex("00");
    Run t(c, kPageTest); t.press(kTest); CHECK(t.v(sTest) == kPassed && c.commands.empty());
    Run r(c, kPageFilter); r.go(5000);
    CHECK(r.v(sFilter) == kFilterNormal && r.v(sSoot10) == 250 && r.v(sExhaust) == 200 && r.v(sPressure) == 48 && r.v(sSinceKm) == 400 && r.v(sAverageKm) == 400 && r.v(sCount) == 123);
    c.did[0x467E] = hex("00 00 00 02"); c.did[0x44EF] = hex("52 08"); r.go(3500); CHECK(r.v(sFilter) == kFilterBurning && r.v(sExhaust) == 607);
    c.did[0x467E] = hex("00 00 00 00"); r.go(200000); CHECK(r.v(sFilter) == kFilterBurning);                         // still hot
    c.did[0x44BF] = hex("00 00 00 64"); c.did[0x44B8] = hex("00 7C"); r.go(7000); CHECK(r.v(sFilter) == kFilterDone); r.go(20000); CHECK(r.v(sCount) == 124);
    r.go(620000); CHECK(r.v(sFilter) == kFilterNormal);
    c.did[0x467E] = hex("00 00 00 02"); r.go(4000); c.did[0x467E] = hex("00 00 00 00"); c.did[0x44EF] = hex("1F 40"); r.go(100000); CHECK(r.v(sFilter) == kFilterBurning); r.go(100000); CHECK(r.v(sFilter) == kFilterInterrupted);
    { Run q(c, kPageFilter); c.did[0x44C2] = hex("01"); q.go(30000); CHECK(q.v(sFilter) == kFilterBlocked); }
    c.silentAfter = 0; r.go(8000); CHECK(r.v(sFilter) == kFilterUnknown && r.v(sSoot10) == kUnknown);
    CHECK(c.commands.empty());                                                                                       // only the button asks for something
}
static void values() {
    // every kind of unit: with a plain question and by list, the early and the late DDE 7, the DDE 8; four and six cylinders
    static const uint32_t kUnits[] = {0x0F10A0, 0x0F1740, 0x0F17BC, 0x0F1F80, 0x0F1F90, 0x0F1FE8, 0x0F1FF8};
    for (int n = 0; n < 7 * 4; ++n) {
        const uint32_t index = kUnits[n / 4];
        const bool six = n & 1, plain = (n & 2) || index >= 0x0F1FE8;
        Car c = passed(index); c.plain = plain; engineValues(c, index, six);
        { Run r(c, kPageTurbo); r.go(6000);
          CHECK(r.v(sBoost) == 1250 && r.v(sBoostWant) == 1300 && r.v(sTurboRpm) == 152590 && r.v(sAirMass) == 412 && r.v(sIntake) == 24 && r.v(sCooled) == 41);
          CHECK(r.v(sRail) == kUnknown); }
        { Run r(c, kPageInjection); r.go(8000);
          CHECK(r.v(sRail) == 812 && r.v(sRailWant) == 820 && r.v(sQuantity10) == 184 && r.v(sFuelTemp) == 47);
          CHECK(r.v(sCylinder100) == 25 && r.v(sCylinder100 + 1) == -12 && r.v(sCylinder100 + 2) == 0 && r.v(sCylinder100 + 3) == -140);
          CHECK(r.v(sCylinder100 + 4) == (six ? 50 : kUnknown) && r.v(sCylinderLast) == (six ? -50 : kUnknown)); }
        { Run r(c, kPageBattery); r.go(4000); CHECK(r.v(sOutsideTemp) == -8);
          CHECK(r.v(sVolt10) == 143 && r.v(sAmpere10) == -125 && r.v(sBatteryTemp) == 19 && r.v(sAlternator) == 46 && r.v(sLoad) == 38); }
        { Run r(c, kPageGearbox); r.go(3000); CHECK(r.v(sGearboxOil) == 84 && r.v(sClutch) == kUnknown); }      // nobody answers as a gearbox
        gearboxValues(c, 77, 4);
        { Run r(c, kPageGearbox); r.go(3000); CHECK(r.v(sGearboxOil) == 77 && r.v(sClutch) == kClutchLocked); }
        CHECK(c.commands.empty());                         // these pages never change anything
    }
    // petrol: every unit that tells these values, only with plain questions; the older units are asked nothing, only their gearbox is
    static const uint32_t kPetrol[] = {0x0F13F0, 0x0F1910, 0x0F2220, 0x0F1810, 0x0F17F0, 0x0F1EA0, 0x0F1A20, 0x0F1A10, 0x0F1D20, 0x0F1D22, 0x0F1D26, 0x0F2424, 0x0F2428, 0x0F2429, 0x0F25A0, 0x0F25A2};
    static const uint32_t kOthers[] = {0x0F13E0, 0x0F1370, 0x0F1090, 0x0F1380};
    for (int n = 0; n < 16 + 4; ++n) {
        const uint32_t index = n < 16 ? kPetrol[n] : kOthers[n - 16];
        CHECK(tellsPetrol(index) == (n < 16));
        Car c = passed(index); petrolValues(c);
        { Run r(c, kPageInjection); r.go(8000);
          if (n < 16) {
              CHECK(r.v(sRail) == 198 && r.v(sRailWant) == 200 && r.v(sQuantity10) == 213 && r.v(sFuelTemp) == 45);
              CHECK(r.v(sLambda100) == 99 && r.v(sLambdaWant100) == 100 && r.v(sMix100) == 325 && r.v(sMixLearned100) == -150);
          } else CHECK(r.v(sRail) == kUnknown && r.v(sLambda100) == kUnknown && r.v(sMix100) == kUnknown);
          for (int i = sCylinder100; i <= sCylinderLast; ++i) CHECK(r.v(i) == kUnknown);
          for (int i = 0; i < 20 && n < 16; ++i) { c.did[0x58EF] = be16((60 + 7 * i) / .005); r.go(1500); CHECK(r.v(sRail) == 60 + 7 * i); }
          c.did.erase(0x4522); c.did[0x5889] = hex("FF FF"); r.go(8000); CHECK(r.v(sQuantity10) == kUnknown && r.v(sLambda100) == kUnknown && r.v(sRailWant) == (n < 16 ? 200 : kUnknown)); }
        const bool there = n < 16, first = index == 0x0F13F0;
        { Run r(c, kPageTurbo); r.go(6000);
          CHECK(r.v(sBoost) == (there ? 820 : kUnknown) && r.v(sBoostWant) == (there ? 850 : kUnknown) && r.v(sBoostDrive10) == (there ? 452 : kUnknown) && r.v(sAirMass) == (there ? 318 : kUnknown));
          CHECK(r.v(sIntake) == (there ? 24 : kUnknown) && r.v(sCooled) == (there && !first ? 38 : kUnknown) && r.v(sTurboRpm) == kUnknown && r.v(sRail) == kUnknown);
          for (int i = 0; i < 10 && there; ++i) { c.did[0x4205] = be16((900 + 90 * i) * 12.8); r.go(1000); CHECK(r.v(sBoost) == 90 * i - 100); }
          c.did[0x4201] = hex("00 00"); r.go(61000); CHECK(r.v(sBoost) == kUnknown && r.v(sBoostWant) == kUnknown); }      // no air outside: no value
        { Run r(c, kPageBattery); r.go(6000);
          CHECK(r.v(sVolt10) == (there ? 143 : kUnknown) && r.v(sAmpere10) == (there ? -125 : kUnknown) && r.v(sBatteryTemp) == (there ? 21 : kUnknown) && r.v(sOutsideTemp) == (there ? -9 : kUnknown));
          CHECK(r.v(sAlternator) == (there && !first ? 46 : kUnknown) && r.v(sLoad) == (there ? 50 : kUnknown));
          if (there && !first) {                           // the alternator's current has a sign
              static const int kRaw[] = {0xFFFF, 0xFFE8, 0, 0x7FFF, 0x8000}, kIs[] = {0, -3, 0, kUnknown, kUnknown};
              for (int i = 0; i < 5; ++i) { c.did[0x4604] = be16(kRaw[i]); r.go(3000); CHECK(r.v(sAlternator) == kIs[i]); }
          }
          c.did[0x5853] = hex("00 00"); c.did[0x5852] = hex("00 00"); c.did[0x5817] = index >= 0x0F2424 ? hex("00 00") : hex("00"); r.go(30000);
          CHECK(r.v(sVolt10) == kUnknown && r.v(sAmpere10) == kUnknown && r.v(sOutsideTemp) == kUnknown); }
        { Run r(c, kPageGearbox); r.go(5000); CHECK(r.v(sGearboxOil) == (there && !first ? 84 : kUnknown) && r.v(sClutch) == kUnknown); }      // a manual one
        gearboxValues(c, 77, 4);
        { Run r(c, kPageGearbox); r.go(5000); CHECK(r.v(sGearboxOil) == 77 && r.v(sClutch) == kClutchLocked); }
        CHECK(c.commands.empty() && !c.lists);
    }
    {   // an older engine: none of its unit's values is asked for, whatever the page; an unknown one: nothing at all
        Car c = passed(0x0F1370); petrolValues(c); gearboxValues(c, 77, 0); Run r(c, kPageGearbox); r.go(2000); CHECK(r.v(sGearboxOil) == 77 && r.v(sClutch) == kClutchOpen);
        c.others.erase(kGearbox); r.go(40000); CHECK(r.v(sGearboxOil) == kUnknown && r.v(sClutch) == kUnknown);
        Car d = passed(0x123456); petrolValues(d); gearboxValues(d, 77, 0); for (int p = kPageTurbo; p <= kPageGearbox; ++p) { Run q(d, p); q.go(3000); for (int i = sBoost; i <= sClutch; ++i) CHECK(q.v(i) == kUnknown); }
    }
    {   // discussion 2: the later DME 8 has rail pressure, its target and the alternator's current under other numbers
        Car c = passed(0x0F2428); petrolValues(c); c.did.erase(0x58EF); c.did.erase(0x5837); c.did.erase(0x4604);
        { Run r(c, kPageInjection); r.go(8000); CHECK(r.v(sRail) == kUnknown && r.v(sRailWant) == kUnknown && r.v(sQuantity10) == 213); }        // neither: a dash
        c.did[0x5658] = be16(198.4 / .02); c.did[0x56C1] = be16(200 / .02); c.did[0x598A] = be16(46 * 8);
        { Run r(c, kPageInjection); r.go(5000); CHECK(r.v(sRail) == 198 && r.v(sRailWant) == 200 && r.v(sQuantity10) == 213 && r.v(sAlternator) == kUnknown);
          for (int i = 0; i < 20; ++i) { c.did[0x5658] = be16((60 + 7 * i) / .02); r.go(500); CHECK(r.v(sRail) == 60 + 7 * i); }
          r.w.page = kPageBattery; r.go(4000); CHECK(r.v(sAlternator) == 46 && r.v(sVolt10) == 143 && r.v(sRail) == kUnknown);
          c.did[0x598A] = be16(0xFFE8); r.go(3000); CHECK(r.v(sAlternator) == -3);
          r.w.page = kPageInjection; r.go(4000); CHECK(r.v(sRail) == 193 && r.v(sRailWant) == 200); }
        CHECK(c.commands.empty() && !c.lists);
        Car d = passed(0x0F1D22); petrolValues(d); d.did.erase(0x58EF); d.did[0x5658] = be16(198.4 / .02); Run r(d, kPageInjection); r.go(8000); CHECK(r.v(sRail) == kUnknown);      // the other units do not have them
        Car e = passed(0x0F2428); petrolValues(e); e.did[0x5658] = be16(1); Run q(e, kPageInjection); q.go(8000); CHECK(q.v(sRail) == 198);       // the first number goes first
    }
    for (int n = 0; n < 2; ++n) {   // discussion 2: the car says "not now" to all values of a page that was just opened. They are there soon, not after 30 s
        Car c = passed(0x0F2428); petrolValues(c); Run r(c, n ? kPageInjection : kPageTurbo); r.go(3000);
        r.w.page = kPageBattery; c.busy = 6; r.go(600); CHECK(r.v(sVolt10) == kUnknown && !c.busy); r.go(2500);
        CHECK(r.v(sVolt10) == 143 && r.v(sAmpere10) == -125 && r.v(sBatteryTemp) == 21 && r.v(sOutsideTemp) == -9 && r.v(sAlternator) == 46 && r.v(sLoad) == 50);
    }
    {   // the same with a diesel's list: it is made once the car wants to, and then it stays
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90); Run r(c, kPageTurbo); r.go(3000);
        r.w.page = kPageBattery; c.busy = 6; r.go(4000); CHECK(r.v(sVolt10) == 143 && r.v(sAlternator) == 46 && r.v(sLoad) == 38);
        const int lists = c.lists; r.go(20000); CHECK(c.lists == lists);
    }
    {   // one value that is never there now does not slow the others down
        Car c = passed(0x0F2428); petrolValues(c); c.later = 0x59D4; Run r(c, kPageTurbo); r.go(20000); c.laters = 0;
        for (int i = 0; i < 20; ++i) { c.did[0x4205] = be16((900 + 90 * i) * 12.8); r.go(1000); CHECK(r.v(sBoost) == 90 * i - 100 && r.v(sCooled) == kUnknown); }
        CHECK(c.laters >= 3 && c.laters <= 5); c.later = 0; r.go(6000); CHECK(r.v(sCooled) == 38);
    }
    {   // a diesel has no mixture values, and the other engine's numbers mean nothing there
        Car c = passed(0x0F1F90); engineValues(c, 0x0F1F90); petrolValues(c); Run r(c, kPageInjection); r.go(20000);
        CHECK(r.v(sRail) == 812 && r.v(sLambda100) == kUnknown && r.v(sMixLearned100) == kUnknown && !tellsPetrol(0x0F1F90) && !tellsPetrol(0x0F1FE8) && !tellsPetrol(0x123456));
    }
    {   // boost has to move: at least every second, whatever else the page wants, by list too (40 ms for each question here, 70 in the car)
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90); Run r(c, kPageTurbo); r.go(5000);
        for (int i = 0; i < 20; ++i) { c.did[0x4841] = be16((2000 + 50 * i) / .15259022); r.go(1000); CHECK(r.v(sBoost) == 1000 + 50 * i); }
    }
    {   // a value the unit refuses, or does not know itself, is a dash; the others go on, and it is not asked for all the time
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90); c.did.erase(0x4D67); c.did[0x47DC] = hex("FF FF"); c.did[0x4843] = hex("00 00"); Run r(c, kPageTurbo); r.go(8000);
        CHECK(r.v(sTurboRpm) == kUnknown && r.v(sAirMass) == kUnknown && r.v(sCooled) == kUnknown && r.v(sBoost) == 1250 && r.v(sIntake) == 24);
        engineValues(c, 0x0F1F90); r.go(8000); CHECK(r.v(sTurboRpm) == kUnknown && r.v(sAirMass) == 412 && r.v(sCooled) == 41); r.go(30000); CHECK(r.v(sTurboRpm) == 152590);
        c.did.erase(0x4CF0); r.go(70000); CHECK(r.v(sBoost) == kUnknown && r.v(sBoostWant) == kUnknown);      // without the air outside there is no boost
    }
    { Car c = passed(0x0F1F90); engineValues(c, 0x0F1F90); c.did[0x46F0] = hex("FF"); Run r(c, kPageGearbox); r.go(3000); CHECK(r.v(sGearboxOil) == kUnknown); c.did[0x46F0] = hex("00"); r.go(3000); CHECK(r.v(sGearboxOil) == kUnknown); }
    {   // the gearbox's own values: every state of the clutch, the ends of the oil's scale, values of one byte, and a gearbox that comes and goes
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90); gearboxValues(c, 90, 0); Run r(c, kPageGearbox); r.go(2000);
        static const int kStates[] = {kClutchOpen, kClutchSlips, kClutchSlips, kClutchLocked, kClutchLocked, kUnknown};
        for (int i = 0; i < 6; ++i) { c.gear[0xDA22] = be16(i); r.go(1000); CHECK(r.v(sClutch) == kStates[i] && r.v(sGearboxOil) == 90); }
        c.gear[0xDA22] = hex("FF FF"); c.gear[0xDA12] = hex("FF FF"); r.go(5000); CHECK(r.v(sClutch) == kUnknown && r.v(sGearboxOil) == 84);      // the engine unit's instead
        c.gear[0xDA22] = hex("02"); c.gear[0xDA12] = hex("78"); r.go(5000); CHECK(r.v(sClutch) == kClutchSlips && r.v(sGearboxOil) == 72);
        c.gear[0xDA12] = hex("FF"); r.go(5000); CHECK(r.v(sGearboxOil) == 84);
        c.gear.erase(0xDA12); c.gear[0xDA22] = be16(3); r.go(5000); CHECK(r.v(sGearboxOil) == 84 && r.v(sClutch) == kClutchLocked);      // refused
        c.others.erase(kGearbox); r.go(5000); CHECK(r.v(sClutch) == kUnknown && r.v(sGearboxOil) == 84);
        gearboxValues(c, 60, 1); r.go(40000); CHECK(r.v(sClutch) == kClutchSlips && r.v(sGearboxOil) == 60);
        r.w.page = kPageBattery; r.go(300); CHECK(r.v(sClutch) == kUnknown && r.v(sGearboxOil) == kUnknown);
    }
    { Car c = passed(0x0F1F90); engineValues(c, 0x0F1F90); gearboxValues(c, 60, 1); c.others[kGearbox] = 0x0F1111; Run r(c, kPageGearbox); r.go(5000);
      CHECK(r.v(sClutch) == kUnknown && r.v(sGearboxOil) == 84); }                            // one that we do not know is not asked
    for (int n = 0; n < 8; ++n) {   // issue 3: every correction is 0. Then the learned ones count, if there are any; with four and with six cylinders, by list and plainly
        const bool six = n & 1, newest = n & 2, some = n & 4;
        const uint32_t index = newest ? 0x0F1FE8 : 0x0F1F90;
        Car c = passed(index); c.plain = newest; engineValues(c, index);
        for (int i = 0; i < 6; ++i) c.did[0x5570 + i] = newest ? be16(32767) : hex("7F FF");
        static const double kLearned[] = {.31, 0, -.27, 1.05, .4, -.4};
        for (int i = 0; i < 6; ++i) {
            const double x = some && (i < 4 || six) ? kLearned[i] : 0;
            c.did[0x5598 + i] = newest ? be16((x + 327.67) * 100) : be16((x + 50) * 65535 / 100);
        }
        Run r(c, kPageInjection); r.go(40000);
        for (int i = 0; i < 6; ++i) {
            const int x = some ? (int)(kLearned[i] * 100 + (kLearned[i] < 0 ? -.5 : .5)) : 0;
            CHECK(r.v(sCylinder100 + i) == (i < 4 || (some && six) ? x : (int)kUnknown));
        }
        CHECK(r.v(sRail) == 812);
        c.did[0x5571] = newest ? be16(32767 + 90) : be16((.9 + 100) * 65535 / 200); r.go(30000);      // as soon as there is one of the usual kind, those count again
        CHECK(r.v(sCylinder100) == 0 && r.v(sCylinder100 + 1) == 90);
    }
    {   // the alternator's load: the better value where the unit has it, and 0 is none while the alternator gives current
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90); c.did[0x425A] = hex("00 00"); Run r(c, kPageBattery); r.go(8000);
        CHECK(r.v(sAlternator) == 46 && r.v(sLoad) == kUnknown);
        c.did[0x5356] = be16(57 / .005); r.go(40000); CHECK(r.v(sLoad) == 57);
        c.did[0x5356] = hex("00 00"); r.go(8000); CHECK(r.v(sLoad) == kUnknown);
        c.did[0x4290] = hex("00"); r.go(8000); CHECK(r.v(sLoad) == 0);                       // engine off
        c.did[0x5356] = hex("FF F0"); c.did[0x425A] = be16(38 / .0030518); r.go(8000); CHECK(r.v(sLoad) == 38);
        c.did[0x4286] = be16((-27 + 200) / .08); r.go(3000); CHECK(r.v(sAmpere10) == 270);   // charging, as in the log of issue 3
    }
    {   // rail pressure has to move on that page too, whatever else is asked for
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90); for (int i = 0; i < 6; ++i) c.did[0x5570 + i] = hex("7F FF"), c.did[0x5598 + i] = hex("7F FF");
        Run r(c, kPageInjection); r.go(10000);
        for (int i = 0; i < 20; ++i) { c.did[0x4748] = be16((400 + 50 * i) / .04577707); r.go(1500); CHECK(r.v(sRail) == 400 + 50 * i); }
    }
    {   // no answer: every value goes, and comes back
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90); Run r(c, kPageBattery); r.go(4000); CHECK(r.v(sVolt10) == 143);
        c.silentAfter = 0; r.go(5000); CHECK(r.v(sVolt10) == kUnknown && r.v(sAlternator) == kUnknown); c.silentAfter = -1; r.go(6000); CHECK(r.v(sVolt10) == 143);
        r.w.page = kPageGearbox; r.go(300); CHECK(r.v(sVolt10) == kUnknown); r.go(2000); CHECK(r.v(sGearboxOil) == 84);      // another page
    }
    // a quarter of an hour on a page must not fill the log (6000 lines), by list with three questions a value. What gets no answer is always written
    static const int kAsking[] = {kPageFilter, kPageTurbo, kPageInjection, kPageBattery, kPageGearbox};
    for (int i = 0; i < 5; ++i) {
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90); c.did[0x467E] = hex("00 00 00 00"); c.did[0x44BE] = hex("06 66");
        Run r(c, kAsking[i]); r.go(5000); CHECK(c.lines > 5); r.go(900000); CHECK(c.lines < 900);
        const int before = c.lines; c.silentAfter = 0; r.go(4000); CHECK(c.lines > before);
    }
    for (int page = kPageTurbo; page <= kPageGearbox; ++page) {
        Car c = passed(0x0F13F0); petrolValues(c); Run r(c, page); r.go(900000); CHECK(c.lines < 900);      // the first N55 refuses some of them
    }
    { Car c = passed(0x0F1D22); engineValues(c, 0x0F1F90); Run r(c, kPageTurbo); r.go(4000); CHECK(r.v(sBoost) == kUnknown && r.v(sAirMass) == kUnknown); }      // petrol
}
static void lists() {
    for (int page = kPageTurbo; page <= kPageBattery; ++page) for (int how = 0; how < 6; ++how) {
        // a diesel's list: every value at once and ten times a second; with a unit that does not take that the values are the same, only slower
        Car c = passed(0x0F1F90); c.plain = false; engineValues(c, 0x0F1F90, true);
        if (how == 1) c.listMost = 1;
        if (how == 2) c.listMost = 4;
        if (how == 3) c.listKeepsLast = true;
        if (how == 4) { c.did.erase(0x4843); c.did.erase(0x4459); c.did.erase(0x425A); }      // some that the unit does not know
        if (how == 5) { c.did.erase(0x4CF0); c.did.erase(0x4748); c.did.erase(0x428D); }      // its first one
        Run r(c, page); r.go(9000);
        const int all[] = {sBoost, sTurboRpm, sAirMass, sIntake, sCooled, sRail, sRailWant, sQuantity10, sFuelTemp, sCylinder100, sCylinderLast, sVolt10, sAmpere10, sBatteryTemp, sAlternator, sLoad, sOutsideTemp};
        const int is[] = {1250, 152590, 412, 24, 41, 812, 820, 184, 47, 25, -50, 143, -125, 19, 46, 38, -8};
        for (int i = 0; i < 17; ++i) {
            const int f = all[i], p = f <= sCooled ? kPageTurbo : f <= sCylinderLast ? kPageInjection : kPageBattery;
            const bool gone = (how == 4 && (f == sCooled || f == sFuelTemp || f == sLoad)) || (how == 5 && (f == sBoost || f == sRail || f == sVolt10));
            CHECK(r.v(f) == (p == page && !gone ? is[i] : kUnknown));
        }
        const int before = c.asked, from = c.t; r.go(10000);
        const bool quick = how == 0 || how >= 4;
        if (quick) CHECK(c.asked - before > 150 && c.lists < 60);            // one question after the other, and hardly one of them about the list
        const unsigned moves = page == kPageTurbo ? 0x47DC : page == kPageInjection ? 0x4715 : 0x4290;
        const int shows = page == kPageTurbo ? sAirMass : page == kPageInjection ? sRailWant : sAlternator;
        for (int i = 0; i < 20; ++i) {
            c.did[moves] = page == kPageTurbo ? be16(1000 + 100 * i) : page == kPageInjection ? be16((400 + 50 * i) / .04577707) : Bytes(1, 20 + i);
            r.go(quick ? 130 : 5000); CHECK(r.v(shows) == (page == kPageTurbo ? 100 + 10 * i : page == kPageInjection ? 400 + 50 * i : 20 + i));
        }
        CHECK((int)c.t > from);
        // another tester made a list of his own, the unit forgot it, or it was gone for a while
        if (c.list.size() > 1) c.list.pop_back();
        r.go(5000); CHECK(r.v(shows) != kUnknown); c.list.clear(); r.go(5000); CHECK(r.v(shows) != kUnknown);
        c.silentAfter = 0; r.go(4000); CHECK(r.v(shows) == kUnknown); c.silentAfter = -1; r.go(12000); CHECK(r.v(shows) != kUnknown);
        r.w.page = page == kPageBattery ? kPageTurbo : page + 1; r.go(9000); CHECK(r.v(shows) == kUnknown && r.v(page == kPageTurbo ? sRailWant : page == kPageInjection ? sAlternator : sAirMass) != kUnknown);
        CHECK(c.commands.empty());
    }
    {   // the filter's page by one list: twice a second instead of every two seconds
        Car c = passed(0x0F1F90); c.plain = false;
        c.did[0x467E] = hex("00 00 00 00"); c.did[0x44BE] = hex("06 66"); c.did[0x44EF] = hex("52 08"); c.did[0x44F8] = hex("59 68"); c.did[0x44BF] = hex("00 06 1A 80");
        c.did[0x44C7] = hex("01 90"); c.did[0x44B8] = hex("00 7B"); c.did[0x44C2] = hex("00");
        Run r(c, kPageFilter); r.go(3000); CHECK(r.v(sSoot10) == 250 && r.v(sSinceKm) == 400 && r.v(sAverageKm) == 400 && r.v(sCount) == 123 && r.v(sExhaust) == 607);
        const int lists = c.lists; r.go(20000); CHECK(c.lists == lists);
        c.did[0x44BE] = hex("0C CC"); r.go(700); CHECK(r.v(sSoot10) == 500);
        r.w.page = kPageTurbo; engineValues(c, 0x0F1F90); r.go(3000); CHECK(r.v(sBoost) == 1250); r.w.page = kPageFilter; r.go(3000); CHECK(r.v(sSoot10) == 500);
    }
    for (int n = 0; n < 2; ++n) {   // petrol, one by one: boost and rail pressure move at least twice a second
        Car c = passed(0x0F1D22); petrolValues(c); Run r(c, n ? kPageInjection : kPageTurbo); r.go(5000);
        for (int i = 0; i < 20; ++i) { c.did[n ? 0x58EF : 0x4205] = be16(n ? (60 + 7 * i) / .005 : (900 + 90 * i) * 12.8); r.go(500); CHECK(r.v(n ? sRail : sBoost) == (n ? 60 + 7 * i : 90 * i - 100)); }
    }
}
// ---- what the installer is told ----
static std::string fits(const std::string& s) {          // y, n or ? for flap drive tune filter turbo injection battery gearbox
    static const char* const k[] = {"flap", "drive", "tune", "filter", "turbo", "injection", "battery", "gearbox"};
    std::string out;
    for (int i = 0; i < 8; ++i) {
        const std::string line = std::string("who: fits ") + k[i] + " ";
        const size_t at = s.find(line);
        out += at == std::string::npos ? '-' : s[at + line.size()] == 'u' ? '?' : s[at + line.size()];
    }
    return out;
}
static bool has(const std::string& s, const char* line) { return s.find(std::string("who: ") + line + "\n") != std::string::npos; }
static void whoTests() {
    static const struct { uint32_t index; const char* fits; const char* name; } k[] = {
        {0x0F13E0, "nyynnnny", "petrol, N52"}, {0x0F1370, "yyynnnny", "petrol, N54"}, {0x0F13F0, "yyynyyyy", "petrol, N55"}, {0x0F1090, "yyynnnny", "petrol, N63"},
        {0x0F1380, "yynnnnny", "petrol, N74"}, {0x0F1A20, "yynnyyyy", "petrol, N63"}, {0x0F1A10, "yynnyyyy", "petrol, S63"}, {0x0F1810, "yyynyyyy", "petrol, N20 or N26"},
        {0x0F17F0, "nyynyyyy", "petrol, N13"}, {0x0F1EA0, "yyynyyyy", "petrol, S55"}, {0x0F2428, "yyynyyyy", "petrol, B38, B48 or B58"},
        {0x0F1F90, "nynyyyyy", "diesel, N47, N57, B37 or B47"}, {0x0F1FF4, "nynyyyyy", "diesel, B47 or B57"}};
    for (size_t i = 0; i < sizeof k / sizeof *k; ++i) {
        Car c = xdrive(); c.index = k[i].index;
        const std::string s = who(c);
        CHECK(fits(s) == k[i].fits && has(s, (std::string("name ") + k[i].name).c_str()) && has(s, "way most") && has(s, "gearbox 0F14B0 known") && has(s, "case 0F1480 known") && has(s, "brakes 0F1060 known"));
        CHECK(c.asked == 4 && c.commands.empty() && s.substr(s.size() - 9) == "who: end\n");
    }
    { Car c(0x0F2428); c.others[kBrakes] = 0x0F1060; c.others[kGearbox] = 0x0F14B8; const std::string s = who(c); CHECK(fits(s) == "ynynyyyy" && has(s, "case silent") && c.asked == 5); }      // rear-wheel drive
    { Car c(0x0F2428); c.others[kBrakes] = 0x0F1060; const std::string s = who(c); CHECK(fits(s) == "ynynyyyn" && has(s, "gearbox silent")); }                      // a manual gearbox
    { Car c(0x0F2428); c.others[kBrakes] = 0x0F1060; c.others[kGearbox] = 0x0F1111; const std::string s = who(c); CHECK(fits(s) == "ynynyyy?" && has(s, "gearbox 0F1111 other")); }
    { Car c(0x0F2428); c.others[kBrakes] = 0x0F2222; c.others[kGearbox] = 0x0F14B8; c.others[kTransferCase] = 0x0F1480; CHECK(fits(who(c)) == "ynynyyyy"); }          // brakes that xDrive does not know
    {   // rear-wheel drive, and the gateway says itself that there is no transfer case. Then the same with the gearbox
        Car c(0x0F1F90); c.others[kBrakes] = 0x0F1060; c.others[kGearbox] = 0x0F14B8; c.refuses[kTransferCase] = 0x25;
        std::string s = who(c); CHECK(fits(s) == "nnnyyyyy" && has(s, "case silent") && has(s, "refused case 25") && c.asked == 5);
        c.refuses[kGearbox] = 0x25; s = who(c); CHECK(fits(s) == "nnnyyyyn" && has(s, "gearbox silent") && has(s, "refused gearbox 25"));
        c.refuses[kGearbox] = c.refuses[kTransferCase] = 0x31; s = who(c);                       // another refusal: nobody knows
        CHECK(fits(s) == "nnnyyyy?" && has(s, "gearbox 000000 other") && has(s, "case 000000 other") && has(s, "refused case 31"));
        c.refuses[kBrakes] = 0x25; s = who(c); CHECK(fits(s)[1] == '?' && has(s, "brakes silent"));
        c.refuses[kEngineUnit] = 0x25; s = who(c); CHECK(fits(s) == "????????" && has(s, "engine silent") && !has(s, "brakes silent") && c.commands.empty());
    }
    { Car c(0x0F2428); const std::string s = who(c); CHECK(fits(s) == "y?ynyyyn" && has(s, "brakes silent")); }
    { Car c = xdrive(); c.index = 0x0F9999; const std::string s = who(c); CHECK(fits(s) == "?y?????y" && has(s, "engine 0F9999 other") && s.find("name") == std::string::npos); }
    { Car c = xdrive(); c.silentAfter = 0; const std::string s = who(c); CHECK(fits(s) == "????????" && has(s, "engine silent") && c.asked == 2 && has(s, "end")); }      // the ignition is off
    { Car c = xdrive(); c.wayNow = kNoWay; const std::string s = who(c); CHECK(s == "who: way none\nwho: end\n" && !c.asked); }
    { Car c = xdrive(); c.wayNow = kByEthernet; CHECK(has(who(c), "way ethernet")); }
}

int main(int argc, char** argv) {              // with a part's number only that part
    const int part = argc > 1 ? atoi(argv[1]) : 0;
    if (!part || part == 1) { forms(); files(); connection(); drive(); tunes(); }
    if (!part || part == 2) { gate(); burnOffTests(); }
    if (!part || part == 3) flap();
    if (!part || part == 4) { diesel(true); diesel(false); }
    if (!part || part == 5) values();
    if (!part || part == 6) { lists(); whoTests(); }
    printf(g_failed ? "test_control: %d of %d FAILED\n" : "test_control: all OK (%d failed, %d checks)\n", g_failed, g_checks);
    return g_failed != 0;
}
