// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The menu entry, the two files in RAM and the program's logic together, on a pretend car. Prints what the pages show, for preview.py.
//   CAR_CONTROL_DIR=<empty folder> test_app > dump.txt
#include "car.hpp"
#include "../../car-info/tests/framework.hpp"
void* carControlTestSym(const char* name);
uint32_t carControlTestMs();
void carControlTestRun();
#define CAR_CONTROL_LOG "/dev/null"
#include "../nbt_car_control_app.cpp"

static Car* g_car;
static Control* g_program = NULL;
static int g_starts = 0;
static bool g_works = true;
uint32_t carControlTestMs() { return g_car->t; }
void carControlTestRun() { ++g_starts; if (g_works && !g_program) g_program = new Control(*g_car, *g_car); }
static void* g_runVt[5];
void* carControlTestSym(const char* name) {
    static bmw::IDispatcher d;
    static bmw::Bundle b;
    static bmw::PluginApp probe(d, "probe", b, b);
    if (strstr(name, "RunnableE")) return g_runVt;
    return bmw::g_shifted ? NULL : (*reinterpret_cast<void***>(&probe))[strstr(name, "onError") ? 19 : strstr(name, "onInit") ? 20 : 21];
}
static bmw::IPluginApp* create() {
    static bmw::IDispatcher d;
    static bmw::Bundle b;
    return pluginAppInfo.create(d, "NbtCarControl4", b, b);
}
static void programTick() {                             // main.cpp's loop
    if (!g_program) return;
    static Want w;
    get(w);
    g_program->tick(w);
    Status s = g_program->status();
    s.ms = g_car->t;
    put(s);
}
static void programEnd() { delete g_program; g_program = NULL; unlink(kStatusFile); }
static void run(int ticks) {
    for (ticks *= 2; ticks--;) {                         // the app's turn is a tenth of a second
        programTick();
        if (bmw::Runnable* r = bmw::g_posted) {
            bmw::g_posted = 0;
            bmw::g_sent = 0;
            reinterpret_cast<void (*)(void*)>((*reinterpret_cast<void***>(r))[2])(r);
            CHECK(bmw::g_sent <= kPerTick);
        }
        g_car->t += kTickMs;
    }
}
static void focusOn(int state, bool on) { bmw::Parcel p(on); CHECK(bmw::g_focus.count(state)); bmw::g_focus[state].stub(0, p); }
enum { sFlapPage = 11, sDrivePage, sTunePage, sFilterPage, sTurboPage, sInjectionPage, sBatteryPage, sGearboxPage, sFlapTest = 21, sDriveTest, sTuneTest, sFilterTest, sTurboTest };      // the hmiStates
static void press(unsigned action) { bmw::Parcel p; CHECK(bmw::g_action.count(action)); bmw::g_action[action].stub(0, p); }
static void go(int from, int to) {                       // from page to page, also from entry to entry: the next one may come before the other has gone
    focusOn(to, true);
    focusOn(from, false);
    run(12);
}
static void test(int from, unsigned action) {            // the button for the connection test, then iDrive opens the page the event is for
    const size_t n = bmw::g_events.size();
    press(action);
    run(2);
    const int to = from + 10;
    CHECK(bmw::g_events.size() == n + 1 && (bmw::g_events.back() - kEvent1) / kEventN + kFirstTest == (unsigned)to);
    go(from, to);
}
static unsigned text(int row) { return bmw::g_text[row]; }
static bool lies(const unsigned short* p) { return bmw::g_image[p[0]] == p[1]; }      // a state's picture is over the large one
// what a number on the page says; a dash for no value is a minus too
static std::string reads(const Number& n, const Number* part = NULL) {
    std::string s;
    for (const Number* p = &n; p; p = p == &n ? part : NULL) {
        if (p != &n) s += '.';
        for (int i = 0; i < p->nOdd + p->nEven; ++i)
            for (int g = 0; g <= kGlyphDash; ++g)
                if (bmw::g_image[i < p->nOdd ? p->odd[i] : p->even[i - p->nOdd]] == p->glyphs[0][g]) { s += g < 10 ? '0' + g : '-'; break; }
    }
    return s;
}
static int litOf(const Gauge& g) {
    int lit = 0;
    for (int b = 0; b < g.blocks; ++b)
        for (int i = 0; i <= g.per; ++i)
            if (bmw::g_image[g.at[b]] == g.pic[0][b * (g.per + 1) + i]) { lit += i; break; }
    return lit;
}
static void dump(const char* name, int page) {
    printf("#page %s %d\n", name, page);
    for (std::map<unsigned, unsigned>::iterator i = bmw::g_text.begin(); i != bmw::g_text.end(); ++i) printf("t %u %u\n", i->first, i->second);
    for (std::map<unsigned, unsigned>::iterator i = bmw::g_image.begin(); i != bmw::g_image.end(); ++i) printf("i %u %u\n", i->first, i->second);
}
static void begin(Car& c, int page) {
    g_car = &c;
    bmw::g_text.clear(); bmw::g_image.clear();
    bmw::IPluginApp* a = create();
    CHECK(a && reinterpret_cast<bmw::PluginApp*>(a)->onInit() && !exists("loading"));
    focusOn(page, true);
    run(12);
}
static void end(int page) {
    focusOn(page, false);
    run(3);
    Want w;
    CHECK(get(w) && w.page == kPageNone);
    CHECK(!bmw::g_posted || g_shownMs);                   // no tick without a page
    bmw::PluginApp* a = g_app;
    a->onFinalize();
    pluginAppInfo.destroy(reinterpret_cast<bmw::IPluginApp*>(a));
    bmw::g_posted = 0; g_ticking = false; g_startedMs = g_firstMs = 0;
    programEnd();
}

int main() {
    Car first(0x0F1910);
    g_car = &first;
    CHECK(!create());                                     // without the file on: no entry
    put("on");
    put("crashed"); CHECK(!create()); drop("crashed");
    put("showing"); CHECK(!create() && exists("crashed")); drop("crashed"); CHECK(!exists("showing"));
    bmw::g_shifted = true; CHECK(!create() && !exists("loading")); bmw::g_shifted = false;

    {   // an N55 with xDrive, from the first start
        Car& c = first;
        c.others[kBrakes] = 0x0F1060; c.others[kTransferCase] = 0x0F1480; c.others[kGearbox] = 0x0F14B0;
        begin(c, sFlapPage);
        CHECK(g_starts == 1 && text(kOpenTestFlapRow) == kTLink + 5);
        press(kFlapOpenAction); run(5);
        CHECK(c.commands.empty() && text(kFlapWhyRow) == kTWhy + kTestFirst && !lies(kFlapOpened) && !lies(kFlapClosed));
        dump("flap-first", sFlapPage);
        test(sFlapPage, kOpenTestFlapAction);
        CHECK(text(kEngineFlapRow) == kTEngine + kN55 && !bmw::g_text.count(kEngineDriveRow));
        press(kTestStartFlapAction); run(3);
        CHECK(text(kTestResultFlapRow) == kTTestResult + 2 && text(kStepGearboxFlapRow) == kTStepGearbox + 1);
        dump("test", sFlapTest);
        go(sFlapTest, sFlapPage);
        CHECK(text(kOpenTestFlapRow) == kTLink + 6);
        press(kFlapOpenAction); press(kFlapOpenAction); press(kFlapCloseAction); run(4);      // three quick presses: only the first counts
        CHECK(c.commands.size() == 1 && c.commands[0] == "12:2F60C103FF000AFF" && text(kFlapRow) == kTFlap + 1);
        CHECK(lies(kFlapOpened) && !lies(kFlapClosed));
        press(kFlapTypeAction); CHECK(!exists("flap.electric"));                             // not while it is held
        dump("flap", sFlapPage);
        // from one entry to the next right after a press: it is carried out once, and never again
        press(kFlapAutoAction); run(3); press(kFlapOpenAction); go(sFlapPage, sDrivePage); go(sDrivePage, sFlapPage); go(sFlapPage, sTunePage); go(sTunePage, sFlapPage);
        CHECK(c.count("12:2F60C103FF000AFF") == 2);
        press(kFlapAutoAction); run(3); press(kFlapTypeAction); CHECK(exists("flap.electric") && text(kFlapTypeRow) == kTFlapType + 1);
        press(kFlapCloseAction); run(3); CHECK(c.commands.back() == "12:2F60FD03E6660AFF" && lies(kFlapClosed) && !lies(kFlapOpened));
        dump("flap-closed", sFlapPage);
        press(kFlapAutoAction); run(3);
        go(sFlapPage, sDrivePage);
        CHECK(text(kDriveRow) == kTDrive + kDriveAll && text(kOpenTestDriveRow) == kTLink + 6);         // passed in one entry, passed in all
        const size_t n = c.commands.size();
        press(kDriveRearAction); run(3); CHECK(c.commands.size() == n && text(kDriveRearRow) == kTDriveRear + 1);
        dump("drive", sDrivePage);
        go(sDrivePage, sFlapPage); go(sFlapPage, sDrivePage); press(kDriveRearAction); run(3);
        CHECK(c.commands.size() == n && text(kDriveRearRow) == kTDriveRear + 1);              // another entry in between: it asks again
        run(35); CHECK(text(kDriveRearRow) == (unsigned)kTDriveRear);                         // the first press is forgotten
        press(kDriveRearAction); run(3); CHECK(c.commands.size() == n);
        press(kDriveRearAction); run(4); CHECK(c.commands.size() == n + 1 && c.awd == 0 && text(kDriveRow) == kTDrive + kDriveRear && text(kDriveRearRow) == (unsigned)kTDriveRear);
        dump("drive-rear", sDrivePage);
        press(kDriveAllAction); run(4); CHECK(c.awd == 1);
        go(sDrivePage, sTunePage);
        press(kSetMap2Action); run(3); CHECK(c.commands.size() == n + 2 && text(kTuneWhyRow) == kTWhy + kNotThisCar);
        press(kTuneAction); run(3); CHECK(exists("tune.1"));
        press(kSetMap2Action); run(3); CHECK(c.commands.back() == "12:2F0101" && text(kMapRow) == kTMap + 2 && bmw::g_image[kMapNumber[0]] == kMapNumber[3]);
        press(kCoolingAction); run(3); CHECK(c.commands.back() == "12:2F0301" && text(kCoolingRow) == kTCooling + 2);
        press(kCoolingAction); run(3); CHECK(c.commands.back() == "12:2F0300");
        dump("tune", sTunePage);
        test(sTunePage, kOpenTestTuneAction); CHECK(text(kTestResultTuneRow) == kTTestResult + 2); go(sTuneTest, sFilterPage);
        dump("petrol", sFilterPage);
        CHECK(bmw::g_image[kFilterWord[0]] == kFilterWord[1 + 7]);
        press(kBurnOffAction); run(3); CHECK(bmw::g_image[kFilterWord[0]] == kBurnWord[kNotThisCar] && !lies(kBurnPanel));
        go(sFilterPage, sTurboPage); CHECK(bmw::g_image[kTurboWord[0]] == kTurboWord[1] && reads(kTurboDial, &kTurboDialPart) == "-.--"); go(sTurboPage, sFilterPage);      // a unit that has them, but tells none
        CHECK(exists("proven") && !exists("showing"));
        // the program goes away: started again, and nothing waits for it
        const size_t m = c.commands.size();
        go(sFilterPage, sFlapPage);
        g_works = false; programEnd(); const int starts = g_starts; press(kFlapOpenAction); run(60);
        CHECK(g_starts >= starts + 2 && g_starts <= starts + 3 && c.commands.size() == m && text(kOpenTestFlapRow) == kTLink + 7);
        go(sFlapPage, sFilterPage); CHECK(bmw::g_image[kFilterWord[0]] == kFilterWord[1 + 8]);
        press(kBurnOffAction); run(3); CHECK(bmw::g_image[kFilterWord[0]] == kFilterWord[1 + 8] && !lies(kBurnPanel) && c.commands.size() == m);
        g_works = true; go(sFilterPage, sFlapPage); run(40); CHECK(text(kOpenTestFlapRow) == kTLink + 6 && c.commands.size() == m);
        end(sFlapPage);
        drop("tune.1"); drop("flap.electric");
    }
    {   // the button for a burn-off
        Car c(0x0F1F90); c.t = 7000000; c.plain = false; filterValues(c);
        const unsigned place = kFilterWord[0];
        begin(c, sFilterPage); run(20);
        press(kBurnOffAction); run(3); CHECK(bmw::g_image[place] == kBurnWord[kTestFirst] && !lies(kBurnPanel) && c.commands.empty());
        test(sFilterPage, kOpenTestFilterAction); press(kTestStartFilterAction); run(5); go(sFilterTest, sFilterPage); run(20);
        CHECK(bmw::g_image[place] == kFilterWord[1 + kFilterNormal]);
        press(kBurnOffAction); run(3); CHECK(bmw::g_image[place] == kBurnWord[kFine] && lies(kBurnPanel) && c.commands.empty());      // the first press only asks
        dump("burn-ask", sFilterPage);
        go(sFilterPage, sFlapPage); go(sFlapPage, sFilterPage); run(5); CHECK(!lies(kBurnPanel));                                     // another page in between: forgotten
        press(kBurnOffAction); for (const uint32_t t = c.t; c.t - t < 28000; ) run(1); CHECK(lies(kBurnPanel) && c.commands.empty()); run(50); CHECK(!lies(kBurnPanel) && bmw::g_image[place] == kFilterWord[1 + kFilterNormal]);
        press(kBurnOffAction); run(3); CHECK(lies(kBurnPanel) && c.commands.empty());
        press(kBurnOffAction); press(kBurnOffAction); run(4);                                                                          // a third one right after it does nothing
        CHECK(c.commands.size() == 1 && c.commands[0].substr(0, 15) == "12:2E5FB4040605" && !lies(kBurnPanel) && bmw::g_image[place] == kBurnWord[kDone]);
        dump("burn-done", sFilterPage);
        run(140); CHECK(bmw::g_image[place] == kFilterWord[1 + kFilterAskedFor]);
        dump("burn-asked", sFilterPage);
        press(kBurnOffAction); run(3); CHECK(bmw::g_image[place] == kBurnWord[kAlready] && !lies(kBurnPanel)); press(kBurnOffAction); run(3); CHECK(c.commands.size() == 1);
        end(sFilterPage);
    }
    {   // a diesel
        Car c = passed(0x0F1740); c.t = 5000000; c.plain = false;
        c.did[0x467E] = hex("00 00 00 02"); c.did[0x44BE] = hex("06 66"); c.did[0x44EF] = hex("52 08"); c.did[0x44F8] = hex("59 68"); c.did[0x44BF] = hex("00 06 1A 80");
        c.did[0x44C7] = hex("01 90"); c.did[0x44B8] = hex("00 7B"); c.did[0x44C2] = hex("00");
        begin(c, sFlapPage);
        CHECK(text(kFlapRow) == kTFlap + 3);
        go(sFlapPage, sFilterPage);
        run(20); dump("diesel", sFilterPage);
        CHECK(bmw::g_image[kFilterWord[0]] == kFilterWord[1 + kFilterBurning] && lies(kFilterGlow));
        c.did[0x467E] = hex("00 00 00 00"); c.did[0x44EF] = hex("05 00"); c.did[0x44BE] = hex("00 00"); run(20); 
        c.silentAfter = 0; run(20); CHECK(!lies(kFilterGlow)); dump("nothing", sFilterPage);
        CHECK(c.commands.empty());
        // a page may be opened 100 times until iDrive's next start, then no more events
        c.silentAfter = -1;
        test(sFilterPage, kOpenTestFilterAction); CHECK(text(kEngineFilterRow) > (unsigned)kTEngine); go(sFilterTest, sFilterPage);
        for (int i = 0; i < 120; ++i) { press(kOpenTestFilterAction); run(1); }
        std::map<unsigned, int> uses;
        for (size_t i = 0; i < bmw::g_events.size(); ++i) ++uses[bmw::g_events[i]];
        for (std::map<unsigned, int>::iterator i = uses.begin(); i != uses.end(); ++i) CHECK(i->second <= 10 && i->first >= kEvent1 && i->first < kEvent1 + 8 * kEventN);
        for (unsigned i = 0; i < kEventN; ++i) CHECK(uses[kEvent1 + (sFilterTest - kFirstTest) * kEventN + i] == 10);       // all of this page's are used
        CHECK(kEventN * 10 >= 100);
        end(sFilterPage);
    }
    {   // the diesel's other pages, on the unit of issue 1: it wants its values asked for by list
        Car c = passed(0x0F1F90); c.t = 9000000; c.plain = false; engineValues(c, 0x0F1F90); gearboxValues(c, 77, 2);
        begin(c, sTurboPage);
        run(20); dump("turbo", sTurboPage);
        CHECK(reads(kTurboDial, &kTurboDialPart) == "1.25" && reads(kBoostWant, &kBoostWantPart) == "1.30" && reads(kTurboRpm, &kTurboRpmPart) == "152.6" && reads(kAirMass) == "412");
        CHECK(reads(kIntake) == "24" && reads(kCooled) == "41" && litOf(kTurboRing) == 20 && bmw::g_image[kTurboWord[0]] == kTurboWord[1 + 1]);
        c.did[0x4841] = be16(980 / .15259022); c.did[0x42C8] = be16(1000 / .09155413); run(20);      // less than the air outside
        CHECK(reads(kTurboDial, &kTurboDialPart) == "-0.02" && litOf(kTurboRing) == 0);
        test(sTurboPage, kOpenTestTurboAction); CHECK(text(kEngineTurboRow) == kTEngine + kDde7); go(sTurboTest, sInjectionPage);
        run(40); dump("injection", sInjectionPage);
        CHECK(reads(kInjectionDial) == "812" && reads(kRailWant) == "820" && reads(kQuantity, &kQuantityPart) == "18.4" && litOf(kInjectionRing) == 16 && reads(kFuelTemp) == "47");
        CHECK(reads(kCylinder1, &kCylinder1Part) == "0.25" && reads(kCylinder2, &kCylinder2Part) == "-0.12" && reads(kCylinder3, &kCylinder3Part) == "0.00" &&
              reads(kCylinder4, &kCylinder4Part) == "-1.40" && reads(kCylinder5, &kCylinder5Part) == "." && reads(kCylinder6, &kCylinder6Part) == "." && !lies(kLastCylinders));
        c.did[0x4748] = be16(1650 / .04577707); run(20); CHECK(reads(kInjectionDial) == "1650");
        engineValues(c, 0x0F1F90, true); run(150); dump("injection-six", sInjectionPage);
        CHECK(reads(kCylinder5, &kCylinder5Part) == "0.50" && reads(kCylinder6, &kCylinder6Part) == "-0.50" && lies(kLastCylinders));
        go(sInjectionPage, sBatteryPage); run(20); dump("battery", sBatteryPage);
        CHECK(reads(kBatteryDial, &kBatteryDialPart) == "14.3" && reads(kAmpere, &kAmperePart) == "-12.5" && reads(kBatteryTemp) == "19" && reads(kAlternator) == "46" && reads(kLoad) == "38" && reads(kOutsideTemp) == "-8");
        go(sBatteryPage, sGearboxPage); run(10); dump("gearbox", sGearboxPage);
        CHECK(reads(kGearboxDial) == "77" && litOf(kGearboxRing) == 25 && bmw::g_image[kClutch[0]] == kClutch[1 + 1 + kClutchSlips]);
        c.gear[0xDA22] = be16(4); run(10); dump("gearbox-locked", sGearboxPage); CHECK(bmw::g_image[kClutch[0]] == kClutch[1 + 1 + kClutchLocked]);
        c.others.erase(kGearbox); run(60); dump("gearbox-engine", sGearboxPage);
        CHECK(reads(kGearboxDial) == "84" && litOf(kGearboxRing) == 27 && bmw::g_image[kClutch[0]] == kClutch[1]);
        c.silentAfter = 0; run(40); CHECK(reads(kGearboxDial) == "-" && litOf(kGearboxRing) == 0); dump("no-values", sGearboxPage);
        CHECK(c.commands.empty());
        end(sGearboxPage);
    }
    {   // the other pages with petrol: Turbo has another scale and the boost control in the place of the turbo's speed
        Car c = passed(0x0F1D22); c.t = 9800000; petrolValues(c); gearboxValues(c, 77, 2);
        begin(c, sTurboPage); run(30); dump("turbo-petrol", sTurboPage);
        CHECK(reads(kTurboDial, &kTurboDialPart) == "0.82" && reads(kBoostWant, &kBoostWantPart) == "0.85" && reads(kTurboRpm, &kTurboRpmPart) == "45.2" && reads(kAirMass) == "318");
        CHECK(reads(kIntake) == "24" && reads(kCooled) == "38" && litOf(kTurboRing) == 20 && bmw::g_image[kTurboGround[0]] == kTurboGround[2] && bmw::g_image[kTurboWord[0]] == kTurboWord[1 + 1]);
        go(sTurboPage, sBatteryPage); run(30); dump("battery-petrol", sBatteryPage);
        CHECK(reads(kBatteryDial, &kBatteryDialPart) == "14.3" && reads(kAmpere, &kAmperePart) == "-12.5" && reads(kBatteryTemp) == "21" && reads(kAlternator) == "46" && reads(kLoad) == "50" && reads(kOutsideTemp) == "-9");
        go(sBatteryPage, sGearboxPage); run(20); dump("gearbox-petrol", sGearboxPage);
        CHECK(reads(kGearboxDial) == "77" && bmw::g_image[kClutch[0]] == kClutch[1 + 1 + kClutchSlips] && bmw::g_image[kGearboxWord[0]] == kGearboxWord[1 + 1]);
        CHECK(c.commands.empty()); end(sGearboxPage);
    }
    {   // an older petrol engine: only its gearbox tells something
        Car c = passed(0x0F1370); c.t = 9900000; petrolValues(c); gearboxValues(c, 77, 2);
        begin(c, sTurboPage); run(20); dump("turbo-old", sTurboPage); CHECK(reads(kTurboDial, &kTurboDialPart) == "-.--" && bmw::g_image[kTurboWord[0]] == kTurboWord[1 + 2]);
        go(sTurboPage, sBatteryPage); run(20); CHECK(reads(kOutsideTemp) == "-" && bmw::g_image[kBatteryWord[0]] == kBatteryWord[1 + 2]);
        go(sBatteryPage, sGearboxPage); run(20); dump("gearbox-old", sGearboxPage); CHECK(reads(kGearboxDial) == "77" && bmw::g_image[kGearboxWord[0]] == kGearboxWord[1 + 1]);
        CHECK(c.commands.empty()); end(sGearboxPage);
    }
    for (int n = 0; n < 2; ++n) {   // Injection with petrol: another scale, and lambda and its correction instead of the cylinders; an old unit tells nothing
        Car c = passed(n ? 0x0F1370 : 0x0F1D22); c.t = 9500000 + n * 100000; petrolValues(c);
        begin(c, sInjectionPage); run(40); dump(n ? "injection-old" : "injection-petrol", sInjectionPage);
        if (n) CHECK(reads(kInjectionDial) == "-" && bmw::g_image[kInjectionWord[0]] == kInjectionWord[1 + 2]);
        else {
            CHECK(reads(kInjectionDial) == "198" && reads(kRailWant) == "200" && reads(kQuantity, &kQuantityPart) == "21.3" && reads(kFuelTemp) == "45" && litOf(kInjectionRing) == 24);
            CHECK(reads(kCylinder1, &kCylinder1Part) == "0.99" && reads(kCylinder2, &kCylinder2Part) == "1.00" && reads(kCylinder3, &kCylinder3Part) == "." && reads(kCylinder4, &kCylinder4Part) == ".");
            CHECK(reads(kCylinder5, &kCylinder5Part) == "3.25" && reads(kCylinder6, &kCylinder6Part) == "-1.50" && !lies(kLastCylinders));
            CHECK(bmw::g_image[kInjectionGround[0]] == kInjectionGround[2] && bmw::g_image[kInjectionWord[0]] == kInjectionWord[1 + 1]);
        }
        CHECK(c.commands.empty());
        end(sInjectionPage);
    }
    printf("#handlers");
    for (std::map<unsigned, bmw::ActionDelegate>::iterator i = bmw::g_action.begin(); i != bmw::g_action.end(); ++i) printf(" %u", i->first);
    printf("\n");
    fprintf(stderr, g_failed ? "test_app: %d of %d FAILED\n" : "test_app: all OK (%d failed, %d checks)\n", g_failed, g_checks);
    return g_failed != 0;
}
