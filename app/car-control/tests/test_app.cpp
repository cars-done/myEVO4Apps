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
    while (ticks--) {
        programTick();
        if (bmw::Runnable* r = bmw::g_posted) {
            bmw::g_posted = 0;
            bmw::g_sent = 0;
            reinterpret_cast<void (*)(void*)>((*reinterpret_cast<void***>(r))[2])(r);
            CHECK(bmw::g_sent <= 24);
        }
        g_car->t += 200;
    }
}
static void focusOn(int state, bool on) { bmw::Parcel p(on); CHECK(bmw::g_focus.count(state)); bmw::g_focus[state].stub(0, p); }
enum { sFlapPage = 11, sDrivePage, sTunePage, sFilterPage, sFlapTest = 21, sDriveTest, sTuneTest, sFilterTest };      // the hmiStates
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
        CHECK(bmw::g_image[kFilterWord[0]] == kFilterWord[1 + 6]);
        CHECK(exists("proven") && !exists("showing"));
        // the program goes away: started again, and nothing waits for it
        const size_t m = c.commands.size();
        go(sFilterPage, sFlapPage);
        g_works = false; programEnd(); const int starts = g_starts; press(kFlapOpenAction); run(60);
        CHECK(g_starts >= starts + 2 && g_starts <= starts + 3 && c.commands.size() == m && text(kOpenTestFlapRow) == kTLink + 7);
        go(sFlapPage, sFilterPage); CHECK(bmw::g_image[kFilterWord[0]] == kFilterWord[1 + 7]);
        g_works = true; go(sFilterPage, sFlapPage); run(40); CHECK(text(kOpenTestFlapRow) == kTLink + 6 && c.commands.size() == m);
        end(sFlapPage);
        drop("tune.1"); drop("flap.electric");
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
        // a page may be opened 400 times until iDrive's next start, then no more events
        c.silentAfter = -1;
        test(sFilterPage, kOpenTestFilterAction); CHECK(text(kEngineFilterRow) > (unsigned)kTEngine); go(sFilterTest, sFilterPage);
        for (int i = 0; i < 420; ++i) { press(kOpenTestFilterAction); run(1); }
        std::map<unsigned, int> uses;
        for (size_t i = 0; i < bmw::g_events.size(); ++i) ++uses[bmw::g_events[i]];
        for (std::map<unsigned, int>::iterator i = uses.begin(); i != uses.end(); ++i) CHECK(i->second <= 10 && i->first >= kEvent1 && i->first < kEvent1 + 4 * kEventN);
        end(sFilterPage);
    }
    printf("#handlers");
    for (std::map<unsigned, bmw::ActionDelegate>::iterator i = bmw::g_action.begin(); i != bmw::g_action.end(); ++i) printf(" %u", i->first);
    printf("\n");
    fprintf(stderr, g_failed ? "test_app: %d of %d FAILED\n" : "test_app: all OK (%d failed, %d checks)\n", g_failed, g_checks);
    return g_failed != 0;
}
