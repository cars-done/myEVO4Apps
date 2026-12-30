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
static void focusOn(int page, bool on) { bmw::Parcel p(on); CHECK(bmw::g_focus.count(kFirstState + page)); bmw::g_focus[kFirstState + page].stub(0, p); }
static void press(unsigned action) { bmw::Parcel p; CHECK(bmw::g_action.count(action)); bmw::g_action[action].stub(0, p); }
static void go(int from, unsigned action, int to) {      // the button, then iDrive opens the page the event is for
    const size_t n = bmw::g_events.size();
    press(action);
    run(2);
    CHECK(bmw::g_events.size() == n + 1 && (bmw::g_events.back() - kEvent1) / kEventN + kPageMain == (unsigned)to);
    focusOn(to, true);
    focusOn(from, false);
    run(12);
}
static unsigned text(int row) { return bmw::g_text[row]; }
static bool lies(const unsigned short* p) { return bmw::g_image[p[0]] == p[1]; }      // a state's picture is over the large one
static void dump(const char* name, int page) {
    printf("#page %s %d\n", name, kFirstState + page);
    for (std::map<unsigned, unsigned>::iterator i = bmw::g_text.begin(); i != bmw::g_text.end(); ++i) printf("t %u %u\n", i->first, i->second);
    for (std::map<unsigned, unsigned>::iterator i = bmw::g_image.begin(); i != bmw::g_image.end(); ++i) printf("i %u %u\n", i->first, i->second);
}
static void begin(Car& c) {
    g_car = &c;
    bmw::g_text.clear(); bmw::g_image.clear();
    bmw::IPluginApp* a = create();
    CHECK(a && reinterpret_cast<bmw::PluginApp*>(a)->onInit() && !exists("loading"));
    focusOn(kPageMain, true);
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
        begin(c);
        CHECK(g_starts == 1 && text(kLinkRow) == kTLink + 5 && text(kEngineRow) == kTEngine + kN55);
        dump("main", kPageMain);
        go(kPageMain, kOpenFlapAction, kPageFlap);
        press(kFlapOpenAction); run(5);
        CHECK(c.commands.empty() && text(kFlapWhyRow) == kTWhy + kTestFirst && !lies(kFlapOpened) && !lies(kFlapClosed));
        press(kBackAction); run(2); focusOn(kPageMain, true); focusOn(kPageFlap, false); run(3);
        go(kPageMain, kOpenTestAction, kPageTest);
        press(kTestStartAction); run(3);
        CHECK(text(kTestResultRow) == kTTestResult + 2 && text(kStepGearboxRow) == kTStepGearbox + 1);
        dump("test", kPageTest);
        go(kPageTest, kOpenFlapAction, kPageFlap);
        press(kFlapOpenAction); press(kFlapOpenAction); press(kFlapCloseAction); run(4);      // three quick presses: only the first counts
        CHECK(c.commands.size() == 1 && c.commands[0] == "12:2F60C103FF000AFF" && text(kFlapRow) == kTFlap + 1);
        CHECK(lies(kFlapOpened) && !lies(kFlapClosed));
        press(kFlapTypeAction); CHECK(!exists("flap.electric"));                             // not while it is held
        dump("flap", kPageFlap);
        press(kFlapAutoAction); run(3); press(kFlapTypeAction); CHECK(exists("flap.electric") && text(kFlapTypeRow) == kTFlapType + 1);
        press(kFlapCloseAction); run(3); CHECK(c.commands.back() == "12:2F60FD03E6660AFF" && lies(kFlapClosed) && !lies(kFlapOpened));
        dump("flap-closed", kPageFlap);
        press(kFlapAutoAction); run(3);
        go(kPageFlap, kOpenDriveAction, kPageDrive);
        CHECK(text(kDriveRow) == kTDrive + kDriveAll);
        const size_t n = c.commands.size();
        press(kDriveRearAction); run(3); CHECK(c.commands.size() == n && text(kDriveRearRow) == kTDriveRear + 1);
        dump("drive", kPageDrive);
        run(35); CHECK(text(kDriveRearRow) == (unsigned)kTDriveRear);                         // the first press is forgotten
        press(kDriveRearAction); run(3); CHECK(c.commands.size() == n);
        press(kDriveRearAction); run(4); CHECK(c.commands.size() == n + 1 && c.awd == 0 && text(kDriveRow) == kTDrive + kDriveRear && text(kDriveRearRow) == (unsigned)kTDriveRear);
        dump("drive-rear", kPageDrive);
        press(kDriveAllAction); run(4); CHECK(c.awd == 1);
        go(kPageDrive, kOpenTuneAction, kPageTune);
        press(kSetMap2Action); run(3); CHECK(c.commands.size() == n + 2 && text(kTuneWhyRow) == kTWhy + kNotThisCar);
        press(kTuneAction); run(3); CHECK(exists("tune.1"));
        press(kSetMap2Action); run(3); CHECK(c.commands.back() == "12:2F0101" && text(kMapRow) == kTMap + 2 && bmw::g_image[kMapNumber[0]] == kMapNumber[3]);
        press(kCoolingAction); run(3); CHECK(c.commands.back() == "12:2F0301" && text(kCoolingRow) == kTCooling + 2);
        press(kCoolingAction); run(3); CHECK(c.commands.back() == "12:2F0300");
        dump("tune", kPageTune);
        go(kPageTune, kOpenFilterAction, kPageFilter); dump("petrol", kPageFilter);
        CHECK(exists("proven") && !exists("showing"));
        // the program goes away: started again, and nothing waits for it
        const size_t m = c.commands.size();
        go(kPageFilter, kOpenFlapAction, kPageFlap);
        g_works = false; programEnd(); const int starts = g_starts; press(kFlapOpenAction); run(60);
        CHECK(g_starts >= starts + 2 && g_starts <= starts + 3 && c.commands.size() == m);
        press(kBackAction); run(2); focusOn(kPageMain, true); focusOn(kPageFlap, false); run(3); CHECK(text(kLinkRow) == kTLink + 7);
        g_works = true; run(40); CHECK(text(kLinkRow) == kTLink + 6 && c.commands.size() == m);
        end(kPageMain);
        drop("tune.1"); drop("flap.electric");
    }
    {   // a diesel
        Car c = passed(0x0F1740); c.t = 5000000; c.plain = false;
        c.did[0x467E] = hex("00 00 00 02"); c.did[0x44BE] = hex("06 66"); c.did[0x44EF] = hex("52 08"); c.did[0x44F8] = hex("59 68"); c.did[0x44BF] = hex("00 06 1A 80");
        c.did[0x44C7] = hex("01 90"); c.did[0x44B8] = hex("00 7B"); c.did[0x44C2] = hex("00");
        begin(c);
        go(kPageMain, kOpenFlapAction, kPageFlap); CHECK(text(kFlapRow) == kTFlap + 3);
        go(kPageFlap, kOpenFilterAction, kPageFilter);
        run(20); dump("diesel", kPageFilter);
        CHECK(bmw::g_image[kFilterWord[0]] == kFilterWord[1 + kFilterBurning] && lies(kFilterGlow));
        c.did[0x467E] = hex("00 00 00 00"); c.did[0x44EF] = hex("05 00"); c.did[0x44BE] = hex("00 00"); run(20); 
        c.silentAfter = 0; run(20); CHECK(!lies(kFilterGlow)); dump("nothing", kPageFilter);
        CHECK(c.commands.empty());
        // a page may be opened 400 times until iDrive's next start, then no more events
        c.silentAfter = -1;
        for (int i = 0; i < 420; ++i) { press(kOpenTestAction); run(1); }
        std::map<unsigned, int> uses;
        for (size_t i = 0; i < bmw::g_events.size(); ++i) ++uses[bmw::g_events[i]];
        for (std::map<unsigned, int>::iterator i = uses.begin(); i != uses.end(); ++i) CHECK(i->second <= 10 && i->first >= kEvent1 && i->first < kEvent1 + 6 * kEventN);
        end(kPageFilter);
    }
    printf("#handlers");
    for (std::map<unsigned, bmw::ActionDelegate>::iterator i = bmw::g_action.begin(); i != bmw::g_action.end(); ++i) printf(" %u", i->first);
    printf("\n");
    fprintf(stderr, g_failed ? "test_app: %d of %d FAILED\n" : "test_app: all OK (%d failed, %d checks)\n", g_failed, g_checks);
    return g_failed != 0;
}
