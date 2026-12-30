// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The menu entry on a pretend iDrive. Prints what the page shows, for preview.py.    SNOW_RAIN_DIR=<empty folder> test_app > dump.txt
#include <stdio.h>
#include "../../car-info/tests/framework.hpp"
#define CHECK(x) do { ++g_checks; if (!(x)) { fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static int g_checks = 0;
void* snowRainTestSym(const char* name);
uint32_t snowRainTestMs();
void snowRainTestRun();
#define SNOW_RAIN_LOG "/dev/null"
#include "../nbt_snow_rain_app.cpp"

static uint32_t g_ms = 1000;
static int g_starts = 0, g_state = kFalling;
static bool g_works = true, g_running = false;
uint32_t snowRainTestMs() { return g_ms; }
void snowRainTestRun() { ++g_starts; g_running = g_works; }
static void* g_runVt[5];
void* snowRainTestSym(const char* name) {
    static bmw::IDispatcher d;
    static bmw::Bundle b;
    static bmw::PluginApp probe(d, "probe", b, b);
    if (strstr(name, "RunnableE")) return g_runVt;
    return bmw::g_shifted ? NULL : (*reinterpret_cast<void***>(&probe))[strstr(name, "onError") ? 19 : strstr(name, "onInit") ? 20 : 21];
}
static Want told() { Want w; get(w); return w; }
static void run(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 250) {
        if (g_running) {                                 // the program: ends when told so or when nobody speaks
            const Want w = told();
            if (!w.on || g_ms - w.ms > 3000) { g_running = false; unlink(kStatusFile); }
            else { Status s; s.ms = g_ms; s.state = g_state; s.perSecond = 25; put(s); }
        }
        if (bmw::Runnable* r = bmw::g_posted) { bmw::g_posted = 0; reinterpret_cast<void (*)(void*)>((*reinterpret_cast<void***>(r))[2])(r); }
        g_ms += 250;
    }
}
static void focus(bool on) { bmw::Parcel p(on); CHECK(bmw::g_focus.count(kPageState)); bmw::g_focus[kPageState].stub(0, p); }
static void press(unsigned a) { bmw::Parcel p; CHECK(bmw::g_action.count(a)); bmw::g_action[a].stub(0, p); }
static void cds(const char* name, const char* json) { CHECK(bmw::g_cds.count(name)); bmw::g_cds[name].stub(0, bmw::BasicString<unsigned short>(json)); }
static bmw::IPluginApp* create() {
    static bmw::IDispatcher d;
    static bmw::Bundle b;
    return pluginAppInfo.create(d, "NbtSnowRain4", b, b);
}
static void begin() {                                    // iDrive starts
    bmw::g_cds.clear(); bmw::g_text.clear(); bmw::g_bool.clear();
    bmw::IPluginApp* a = create();
    CHECK(a && exists("loading") && reinterpret_cast<bmw::PluginApp*>(a)->onInit() && !exists("loading"));
}
static void end(bool ordered) {
    bmw::PluginApp* a = g_app;
    if (ordered) a->onFinalize();
    pluginAppInfo.destroy(reinterpret_cast<bmw::IPluginApp*>(a));
    bmw::g_posted = 0; g_ticking = false; g_startedMs = g_firstMs = 0; g_page = false; g_status = Status(); g_want = Want(); g_halted = false;
    g_temp = kNoTemp; g_wiping = false; g_wetMs = 0;
}
static unsigned text(int row) { return bmw::g_text[row]; }
static void dump(const char* name) {
    printf("#page %s %d\n", name, (int)bmw::g_bool[kSwitchTick]);
    for (std::map<unsigned, unsigned>::iterator i = bmw::g_text.begin(); i != bmw::g_text.end(); ++i) printf("t %u %u\n", i->first, i->second);
}

int main() {
    put("off"); CHECK(!create()); drop("off");
    put("loading"); CHECK(!create() && exists("crashed")); CHECK(!create()); drop("crashed"); CHECK(!exists("loading"));
    bmw::g_shifted = true; CHECK(!create() && !exists("loading")); bmw::g_shifted = false;

    // the first start: off, nothing runs, nothing is asked
    begin();
    CHECK(!bmw::g_posted && g_starts == 0);
    g_ms = 60000;
    focus(true); run(2000);
    CHECK(!bmw::g_bool[kSwitchTick] && text(kNowRow) == kTNow + kNowOff && text(kDrivingRow) == (unsigned)kTDriving && g_starts == 0);
    dump("off");
    cds("driving.gear", "{\"gear\":3}"); cds("driving.gear", "{\"gear\":0}"); cds("driving.gear", "{\"gear\":15}"); cds("driving.speedActual", "{\"speedActual\":0}");
    cds("sensors.PDCStatus", "{\"PDCStatus\":0}");
    CHECK(access(kWantFile, F_OK) != 0);

    // on: stays on when the page is left
    press(kSwitchAction);
    CHECK(exists("falling") && bmw::g_bool[kSwitchTick] && g_starts == 1);
    run(1000);
    Want w = told();
    CHECK(w.on == 1 && w.kind == kSnow && w.amount == kNormal && !w.full && !w.whileDriving && w.gear == 3 && w.pdc == 0 && w.speed == 0);
    CHECK(text(kNowRow) == kTNow + kFalling && text(kPaceRow) == kTPace + 25);
    dump("on");
    focus(false); run(60000);
    CHECK(g_running && g_starts == 1 && told().on == 1 && g_ms - told().ms <= 500);

    // reverse is passed on at once, not with the next tick
    cds("driving.gear", "{\"gear\":2}"); CHECK(told().gear == 2 && told().ms == g_ms);
    cds("sensors.PDCStatus", "{\"PDCStatus\":1}"); CHECK(told().pdc == 1);
    g_state = kInReverse; focus(true); run(500); CHECK(text(kNowRow) == kTNow + kInReverse && text(kPaceRow) == (unsigned)kTPace); dump("reverse");
    g_state = kFalling; cds("driving.gear", "{\"gear\":3}"); cds("sensors.PDCStatus", "{}"); CHECK(told().pdc == kUnknown);
    cds("driving.speedActual", "{\"speedActual\":57}"); run(500); CHECK(told().speed == 57);
    cds("driving.speedActual", "{\"speedActual\":-1}"); run(500); CHECK(told().speed == kUnknown);
    cds("driving.speedActual", "nonsense"); cds("driving.gear", ""); CHECK(told().gear == 3);

    // the rows
    press(kWeatherAction); CHECK(exists("weather.rain") && told().kind == kRain && text(kWeatherRow) == kTWeather + 1);
    press(kAmountAction); CHECK(exists("amount.heavy") && told().amount == kHeavy);
    press(kAmountAction); CHECK(exists("amount.light") && !exists("amount.heavy") && told().amount == kLight);
    press(kTextAction); CHECK(exists("text.full") && told().full == 1);
    press(kDrivingAction); CHECK(exists("driving.shown") && told().whileDriving == 1);
    dump("choices");
    // automatic: temperature and wipers
    press(kWeatherAction); CHECK(exists("weather.auto") && !exists("weather.rain") && told().kind == kNothing);
    cds("controls.windshieldWiper", "{\"windshieldWiper\":1}"); run(500); CHECK(told().kind == kNothing);       // temperature not known
    cds("sensors.temperatureExterior", "{\"temperatureExterior\":7.5}"); run(500); CHECK(told().kind == kRain);
    cds("sensors.temperatureExterior", "{\"temperatureExterior\":-3.5}"); run(500); CHECK(g_temp == -35 && told().kind == kSnow);
    cds("sensors.temperatureExterior", "{\"temperatureExterior\":1.0}"); run(500); CHECK(told().kind == kSnow);
    cds("sensors.temperatureExterior", "{\"temperatureExterior\":1.1}"); run(500); CHECK(told().kind == kRain);
    cds("controls.windshieldWiper", "{\"windshieldWiper\":0}"); run(170000); CHECK(told().kind == kRain); run(15000); CHECK(told().kind == kNothing);
    focus(false);

    // iDrive starts again: all as it was, and not before the unit has been up for a while
    end(true); CHECK(told().on == 0 && exists("falling")); run(500); CHECK(!g_running);
    g_ms = 15000; g_starts = 0;
    begin(); CHECK(g_want.on && g_weather == 2 && g_want.amount == kLight && g_want.full && g_want.whileDriving && bmw::g_posted);
    run(20000); CHECK(g_starts == 0); run(10000); CHECK(g_starts == 1 && g_running);
    // the program dies: started again, but not all the time
    g_running = false; unlink(kStatusFile); g_works = false; g_starts = 0;
    focus(true); run(30000); CHECK(g_starts >= 3 && g_starts <= 6 && text(kNowRow) == kTNow + kNowNoProgram); dump("no-program");
    g_works = true; run(8000); CHECK(g_running && text(kNowRow) == kTNow + kFalling);
    // off is off
    press(kSwitchAction); CHECK(!exists("falling") && told().on == 0 && !bmw::g_bool[kSwitchTick]); run(4000); CHECK(!g_running && text(kNowRow) == kTNow + kNowOff);
    focus(false); g_starts = 0; run(10000); CHECK(!bmw::g_posted && g_starts == 0);
    // off right after on: the program that has just been started hears it
    press(kSwitchAction); press(kSwitchAction); CHECK(told().on == 0);
    end(true);

    // three times down in the first minute
    put("falling"); FILE* f = fopen(Path("trying").s, "w"); fprintf(f, "2\n"); fclose(f);
    begin(); CHECK(g_want.on && !g_halted); end(false);
    f = fopen(Path("trying").s, "w"); fprintf(f, "3\n"); fclose(f);
    begin(); CHECK(!g_want.on && !exists("falling") && !exists("trying"));
    focus(true); run(500); CHECK(text(kNowRow) == kTNow + kNowHalted); dump("halted");
    press(kSwitchAction); run(1000); CHECK(g_want.on && text(kNowRow) == kTNow + kFalling);      // and by hand on again
    end(true);
    fprintf(stderr, "test_app: %d checks OK\n", g_checks);
}
