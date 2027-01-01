// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host test of nbt_car_info_app.cpp against a stand-in for BMW's app framework with the iDrive 4 layout (28 virtual functions;
// onError, onInit, onFinalize in slots 19, 20, 21). Prints what each place shows in some situations, for preview.py.
//   CAR_INFO_DIR=<empty folder> test_car_info > dump.txt
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <map>
#include <string>
#include <vector>

#include "framework.hpp"
void* carInfoTestSym(const char* name);
uint32_t g_ms = 100000;
uint32_t carInfoTestMs() { return g_ms; }
#define CAR_INFO_LOG "/dev/null"
#include "../nbt_car_info_app.cpp"

static void* g_runVt[5];
void* carInfoTestSym(const char* name) {
    static bmw::IDispatcher d;
    static bmw::Bundle b;
    static bmw::PluginApp probe(d, "probe", b, b);
    void** vt = *reinterpret_cast<void***>(&probe);
    if (strstr(name, "RunnableE")) return g_runVt;
    const int slot = strstr(name, "onError") ? 19 : strstr(name, "onInit") ? 20 : 21;
    return bmw::g_shifted ? NULL : vt[slot];
}

namespace {
bmw::IPluginApp* create() {
    static bmw::IDispatcher d;
    static bmw::Bundle b;
    return pluginAppInfo.create(d, "NbtCarInfo4", b, b);
}
bmw::IPluginApp* start() {
    bmw::IPluginApp* a = create();
    assert(a && exists("loading"));
    assert(reinterpret_cast<bmw::PluginApp*>(a)->onInit());     // through the copied vtable
    assert(!exists("loading"));
    return a;
}
void end(bmw::IPluginApp* a) {
    reinterpret_cast<bmw::PluginApp*>(a)->onFinalize();
    pluginAppInfo.destroy(a);
    bmw::g_posted = 0;
}
int g_most = 0;
void run(int ticks) {
    int all = 0;
    for (ticks *= 2; ticks-- && bmw::g_posted;) {         // the app's turn is a tenth of a second
        bmw::Runnable* r = bmw::g_posted;
        bmw::g_posted = 0;
        bmw::g_sent = 0;
        void** vt = *reinterpret_cast<void***>(r);
        reinterpret_cast<void (*)(void*)>(vt[2])(r);
        if (bmw::g_sent > g_most) g_most = bmw::g_sent;
        g_ms += kTickMs;
        all += bmw::g_sent;
    }
    bmw::g_sent = all;
}
void focus(unsigned page, bool on) { bmw::Parcel p(on); bmw::g_focus[page].stub(0, p); }
void press(unsigned action) { bmw::Parcel p; assert(bmw::g_action.count(action)); bmw::g_action[action].stub(0, p); }
void car(const char* prop, const char* json) { bmw::BasicString<unsigned short> v(json); bmw::g_cds[prop].stub(0, v); }
void values(int rpm, int kmh, int nm, int water, int oil) {
    char s[80];
    snprintf(s, sizeof s, "{\"RPMSpeed\":%d}", rpm); car("engine.RPMSpeed", s);
    snprintf(s, sizeof s, "{\"speedActual\":%d}", kmh); car("driving.speedActual", s);
    snprintf(s, sizeof s, "{\"torque\":%d}", nm); car("engine.torque", s);
    snprintf(s, sizeof s, "{\"temperature\":{\"engine\":%d,\"oil\":%d}}", water, oil); car("engine.temperature", s);
}
void dump(const char* name, int page) {
    printf("# %s %d\n", name, page);
    for (std::map<unsigned, unsigned>::iterator i = bmw::g_image.begin(); i != bmw::g_image.end(); ++i) printf("%u %u\n", i->first, i->second);
}
}  // namespace

int main() {
    using namespace bmw;
    // --- lit steps: a red one exactly when the value is in the red ---
    assert(litSteps(48, 7000, 0, 8000, 42, true) == 43 && litSteps(48, 6990, 0, 8000, 42, false) == 42);
    assert(litSteps(32, 117, 20, 130, 28, true) == 29 && litSteps(32, 116, 20, 130, 28, false) == 28);
    assert(litSteps(48, 9000, 0, 8000, 42, true) == 48 && litSteps(48, -50, 0, 600, -1, false) == 0);
    assert(litSteps(48, 300, 0, 600, -1, false) == 24 && litSteps(48, kNone, 0, 600, -1, false) == 0);
    // --- guards ---
    assert(!exists("loading"));
    IPluginApp* a = create();
    assert(a && exists("loading"));
    assert(!create());                                   // a second one is refused and leaves the first one's guard
    assert(exists("loading"));
    pluginAppInfo.destroy(a);
    assert(!create() && exists("crashed") && !exists("loading"));   // iDrive went down before onInit
    assert(!create());
    drop("crashed");
    put("off"); assert(!create()); drop("off");
    g_shifted = true; int gone = g_deleted;
    assert(!create() && g_deleted == gone + 1 && !exists("loading") && !exists("crashed"));   // another iDrive software
    g_shifted = false;
    // --- menu ---
    a = start();
    assert(g_baseInit == 1 && g_text[44] == 10 && g_text[45] == 12);
    assert(!g_posted && g_cds.empty());                  // nothing runs until a page is opened
    focus(10, true); run(5);
    assert(g_events.empty() && g_cds.empty() && !g_image.size());
    press(31); run(1);
    assert(g_events.size() == 1 && g_events[0] == 500);
    focus(10, false); focus(11, true);
    assert(exists("showing"));
    run(1);
    assert(g_cds.size() == 6);
    // --- no values: dashes, and each value asked for a few times only ---
    run(4); dump("none", 11);
    run(60);
    assert(g_gets["engine.torque"] == 5);
    assert(exists("proven") && !exists("showing"));
    // --- the situations of the design ---
    values(2350, 87, 210, 92, 98); run(5); dump("driving", 11);
    g_sent = 0; run(1); assert(g_sent == 0);              // nothing changed, nothing sent
    values(2360, 87, 210, 92, 98); run(1); assert(g_sent > 0 && g_sent <= 3);
    values(7150, 164, 485, 118, 128); run(5); dump("full", 11);
    values(1120, 0, -12, 38, 41); run(5); dump("cold", 11);
    values(890, 7, -120, -12, 151); run(5); dump("odd", 11);
    values(65535, 65535, 32767, 255, 300); run(5); dump("invalid", 11);
    values(7999, 260, 1450, 130, 160); run(5); dump("ends", 11);
    values(6994, 9, 0, 116, 149); run(5); dump("below-red", 11);
    // --- the other style, by the page's own button ---
    values(2350, 87, 210, 92, 98);
    g_events.clear(); press(35); run(1);
    assert(g_events.size() == 1 && g_events[0] == 540);
    focus(12, true); focus(11, false);                   // the new page may come before the old one goes
    assert(g_page == kBars);
    run(6); dump("driving", 12);
    values(7150, 164, 485, 118, 128); run(5); dump("full", 12);
    values(1120, 0, -12, 38, 41); run(5); dump("cold", 12);
    values(6994, 9, -120, -12, 151); run(5); dump("odd", 12);
    assert(g_most <= kPerTick);
    // --- fuel consumption: the two averages, in the car's unit ---
    g_events.clear(); press(38); run(1);
    assert(g_events.size() == 1 && g_events[0] == 580);
    focus(13, true); focus(12, false); run(4); dump("none", 13);
    static const struct { const char* json; int unit, a, b; } kUses[] = {
        {"{\"averageConsumption\":{\"averageConsumption1\":6.4,\"averageConsumption2\":11.8,\"unit\":1}}", 1, 64, 118},
        {"{\"averageConsumption\":{\"averageConsumption1\":38.2,\"averageConsumption2\":9.0,\"unit\":2}}", 2, 382, 90},
        {"{\"averageConsumption\":{\"averageConsumption1\":38,2,\"averageConsumption2\":120.5,\"unit\":3}}", 2, 382, 1205},
        {"{\"averageConsumption\":{\"averageConsumption1\":15.6,\"averageConsumption2\":4095.0,\"unit\":4}}", 3, 156, kNone},
        {"{\"averageConsumption\":{\"averageConsumption1\":0.0,\"averageConsumption2\":409.2,\"unit\":1}}", 1, 0, 4092},
        {"{\"averageConsumption\":{\"averageConsumption1\":6.4,\"averageConsumption2\":7.1,\"unit\":9}}", 0, kNone, kNone},
        {"{}", 0, kNone, kNone}};
    static const char* const kNames[] = {"litres", "mpg", "comma", "km-l", "ends", "unit-unknown", "empty"};
    for (size_t i = 0; i < sizeof kUses / sizeof *kUses; ++i) {
        car("driving.averageConsumption", kUses[i].json); run(4); dump(kNames[i], 13);
        assert(g_useUnit == kUses[i].unit && g_use10[0] == kUses[i].a && g_use10[1] == kUses[i].b);
    }
    car("engine.consumption", "{\"consumption\":51234}");  // only for the log
    g_events.clear(); press(39); run(1); assert(g_events.size() == 1 && g_events[0] == 500);      // its own button: the dials
    focus(12, true); focus(13, false);
    // --- iDrive never answers a question, but changes come soon after one: a steady value stays all the same ---
    for (int i = 0; i < 30; ++i) { values(800 + i * 10, 50 + i % 2, 20 + i, 60 + i, 60 + i); run(i % 3 ? 14 : 23); }
    values(800, 0, 20, 90, 90);
    run(300); assert(g_speed == 0 && g_coolant == 90 && g_oil == 90 && g_rpm == 800);
    // --- a value that goes quiet: kept until iDrive has shown that it answers, then a dash ---
    values(800, 0, 20, 90, 90);
    run(60); assert(g_nm == 20);
    for (int i = 0; i < 4; ++i) { focus(12, false); focus(12, true); run(1); g_ms += 2100; run(1); values(800, 0, 20, 90, 90); }
    assert(g_feed[kFeedNm].answers >= 3);
    run(30); assert(g_nm == 20); run(20); assert(g_nm == kNone);
    // --- away from the page: the tick ends ---
    focus(12, false); focus(10, true); run(3); assert(g_posted);
    focus(10, false); run(1); assert(!g_posted);
    // --- choices ---
    press(33); press(34);
    assert(exists("engine.diesel") && exists("torque.900") && g_text[44] == 11 && g_text[45] == 13);
    focus(11, true); run(1); values(5100, 120, 700, 95, 105); run(6); dump("diesel", 11);
    focus(11, false); focus(12, true); run(8); dump("diesel", 12);
    // --- the events: each used 10 times, then none ---
    g_events.clear();
    for (int i = 0; i < 450; ++i) { press(31); run(1); }
    std::map<unsigned, int> uses;
    for (size_t i = 0; i < g_events.size(); ++i) { assert(g_events[i] >= 500 && g_events[i] < 540); assert(++uses[g_events[i]] <= 10); }
    assert(g_events.size() == 398);                      // two were used above
    end(a);
    assert(g_baseFinal == 1);
    // --- choices are kept; a crash while the pages are first shown ---
    g_cds.clear(); g_watching = false;
    a = start(); assert(g_text[44] == 11 && g_text[45] == 13);
    focus(11, true); assert(!exists("showing")); focus(11, false); run(2); end(a);   // proven before
    drop("proven"); g_cds.clear(); g_watching = false;
    a = start(); focus(11, true); run(3); assert(exists("showing")); end(a);
    assert(!exists("showing"));                          // an ordered end is no crash
    put("showing"); assert(!create() && exists("crashed") && !exists("showing"));
    fprintf(stderr, "test_car_info: all OK (at most %d pictures sent in a tick)\n", g_most);
    return 0;
}
