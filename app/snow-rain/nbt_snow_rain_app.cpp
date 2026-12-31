// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// libNbtSnowRain4.so - the entry "Snow and rain" under Vehicle information (iDrive 4, NBT Evo): a switch for snow or rain over iDrive's screen.
//
// A plug-in app like Car Info (../car-info/nbt_car_info_app.cpp says how). It shows one page and passes on what iDrive knows of the car: gear,
// parking view, speed, and for "automatic" the outside temperature and the wipers. The program nbt-snow-rain beside it draws (src/main.cpp).
// The two talk through two files in RAM (src/shared.hpp). The program runs only while the switch is on; it ends by itself when this app is silent.
//
// iDrive's car data: driving.gear and sensors.PDCStatus are as in our Android Auto entry, seen in cars. driving.speedActual, sensors.temperatureExterior
// {"temperatureExterior":%1.1f} and controls.windshieldWiper {"windshieldWiper":%d} stand in iDrive 4's program; not seen in a car. Taken here: 0 = wipers off.
//
// Files in the app's own folder:
//   falling   the switch is on.   Choices: weather.rain, weather.auto, amount.light, amount.heavy, text.full, driving.shown
//   off       put there by hand: no app
//   loading   there from the app's creation to the end of its onInit;  crashed: it was still there at the next start, no app until it is deleted
//   trying    written by the program: how many times in a row the head unit went down within the first minute of snow. 3: the switch goes off
//   alpha.plain, frames: see src/main.cpp
// Log: /dev/shmem/nbt-snow-rain-menu.log (RAM, at most 64 KiB); the program's: /dev/shmem/nbt-snow-rain.log (at most 512 KiB).
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <new>

#include "shared.hpp"
#include "snow_rain_page.h"

#ifndef CAR_CONTROL_HOST_TEST   // the host test brings a stand-in framework of its own
namespace bmw {
class IDispatcher;
class Bundle;
class Parcel {
public:
    void readBool(bool& value) const;
};
class Runnable;
class IPluginApp;
template <typename T>
class BasicString {
public:
    BasicString(const T* s);
    BasicString(const BasicString& other);
    ~BasicString();
    const T* raw() const { return m_data; }   // the data pointer is its only member
private:
    T* m_data;
};
class TextID {
public:
    explicit TextID(unsigned id);
private:
    unsigned m_storage[4];
};
template <typename R, typename A1, typename A2, typename A3, typename A4>
struct Delegate {
    void* object;
    R (*stub)(void* object, A1 a1);
};
typedef Delegate<bool, const Parcel&, void, void, void> ActionDelegate;
typedef Delegate<bool, const BasicString<unsigned short>&, void, void, void> CdsDelegate;
const size_t kPluginAppStorage = 0x400;   // the constructor writes up to +0x130
class PluginApp {
public:
    PluginApp(IDispatcher& dispatcher, BasicString<char> name, const Bundle& params, const Bundle& config);
    void addHandler(unsigned actionId, const ActionDelegate& handler);
    void addHandler(unsigned id, unsigned kind, const ActionDelegate& handler);   // kind 1: FOCUS of a state
    void updateModel(unsigned modelId, const TextID& text);
    void updateModel(unsigned modelId, bool value);              // raBoolModel: the tick of a checkbox
    void post(Runnable* runnable, unsigned delayMs);
    void cdsAddPropertyChangedEventHandler(BasicString<char>& property, unsigned number, const CdsDelegate& handler);
private:
    unsigned char m_storage[kPluginAppStorage];
};
}  // namespace bmw
#endif
#ifdef CAR_CONTROL_HOST_TEST
void* snowRainTestSym(const char* name);
uint32_t snowRainTestMs();
void snowRainTestRun();
#else
#include <spawn.h>
extern char** environ;
#endif
#ifndef SNOW_RAIN_LOG
#define SNOW_RAIN_LOG "/dev/shmem/nbt-snow-rain-menu.log"
#endif

namespace {
using namespace sky;

enum { kSlotOnError = 19, kSlotOnInit = 20, kSlotOnFinalize = 21, kVtblSlots = 28 };
typedef bool (*OnInitFn)(void*);
typedef void (*OnErrorFn)(void*, unsigned, const void*);
typedef void (*OnFinalizeFn)(void*);
typedef void (*DtorFn)(void*);
enum { kNowOff = kStates, kNowNoProgram, kNowHalted };         // more lines of the list "Now"
const unsigned kHandlerFocus = 1, kTickMs = 250;
const uint32_t kBootMs = 40000, kStartMs = 5000;               // no snow while the head unit is still starting
const uint32_t kWetMs = 180000;                                // the wipers rest in between: it goes on falling this long
const int kTries = 3;
const int kNoTemp = -1000;

void* g_base[kVtblSlots + 2];
void* g_vtbl[kVtblSlots + 2];
bmw::PluginApp* g_app = NULL;
bool g_page = false, g_ticking = false, g_halted = false;
Want g_want;
Status g_status;
int g_weather = 0;                    // 0 snow, 1 rain, 2 automatic
int g_temp = kNoTemp;                 // tenths of a degree
bool g_wiping = false;
uint32_t g_wetMs = 0;                 // when the wipers were last on; 0: never
uint32_t g_startedMs = 0, g_firstMs = 0;      // the last start of the program; the first one without a sign of life since

uint32_t nowMs() {
#ifdef CAR_CONTROL_HOST_TEST
    return snowRainTestMs();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000);
#endif
}
bool since(uint32_t then, uint32_t ms) { return (int32_t)(nowMs() - then) >= (int32_t)ms; }

void* sym(const char* name) {
#ifdef CAR_CONTROL_HOST_TEST
    return snowRainTestSym(name);
#else
    return dlsym(RTLD_DEFAULT, name);
#endif
}

void alog(const char* fmt, ...) {
    struct stat st;
    if (stat(SNOW_RAIN_LOG, &st) == 0 && st.st_size > 64 * 1024) unlink(SNOW_RAIN_LOG);
    const int fd = open(SNOW_RAIN_LOG, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;
    char line[400];
    int n = snprintf(line, sizeof line, "[%u] ", (unsigned)nowMs());
    va_list ap;
    va_start(ap, fmt);
    const int m = vsnprintf(line + n, sizeof line - n - 1, fmt, ap);
    va_end(ap);
    if (m > 0) n += m;
    if (n > (int)sizeof line - 2) n = (int)sizeof line - 2;
    line[n++] = '\n';
    (void)!write(fd, line, n);
    close(fd);
}

// ---- files in the app's own folder ----
const char* dir() {
    static char d[160] = "";
    if (!d[0]) {
        Dl_info info;
        memset(&info, 0, sizeof info);
#ifdef CAR_CONTROL_HOST_TEST
        snprintf(d, sizeof d, "%s/x", getenv("SNOW_RAIN_DIR"));
#else
        snprintf(d, sizeof d, "%s", dladdr(reinterpret_cast<void*>(&dir), &info) && info.dli_fname ? info.dli_fname : "");
#endif
        char* slash = strrchr(d, '/');
        if (slash) *slash = 0;
        else snprintf(d, sizeof d, "/var/opt/hmi/data/rw/Plugins/NbtSnowRain4");
    }
    return d;
}
struct Path {
    char s[200];
    explicit Path(const char* name) { snprintf(s, sizeof s, "%s/%s", dir(), name); }
};
bool exists(const char* name) { return access(Path(name).s, F_OK) == 0; }
bool put(const char* name) {
    const int fd = open(Path(name).s, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    close(fd);
    return true;
}
void drop(const char* name) { unlink(Path(name).s); }

void keep(const char* file, bool yes) { if (yes) put(file); else drop(file); }

// ---- the program beside us ----
bool alive() { return g_status.ms && fresh(g_status.ms, nowMs()); }

void startProgram() {
    g_startedMs = nowMs() | 1u;
    if (!g_firstMs) g_firstMs = g_startedMs;
#ifdef CAR_CONTROL_HOST_TEST
    snowRainTestRun();
#else
    static const char kLog[] = "/dev/shmem/nbt-snow-rain.log";
    struct stat st;
    if (stat(kLog, &st) == 0 && st.st_size > 512 * 1024) unlink(kLog);
    const Path program("nbt-snow-rain");
    chmod(program.s, 0755);
    char* argv[] = {const_cast<char*>(program.s), const_cast<char*>(dir()), NULL};
    const int in = open("/dev/null", O_RDONLY), out = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
    int fdmap[3] = {in, out >= 0 ? out : in, out >= 0 ? out : in};
    struct inheritance inh;
    memset(&inh, 0, sizeof inh);
    inh.flags = SPAWN_SETGROUP | SPAWN_SETSIGDEF | SPAWN_NOZOMBIE;      // iDrive does not wait for its end, so nothing of it may stay
    inh.pgroup = SPAWN_NEWPGROUP;     // not in iDrive's process group
    sigfillset(&inh.sigdefault);
    // iDrive's environment with the search path of our Android Auto script: the layer library asks for others of /opt/sys/lib by name
    static char libs[] = "LD_LIBRARY_PATH=/boot/lib:/lib:/usr/lib:/opt/sys/lib:/opt/mm/lib:/opt/os/lib:/opt/car/lib";
    char* env[200];
    int n = 0;
    for (char** e = environ; e && *e && n < 198; ++e) if (strncmp(*e, "LD_LIBRARY_PATH=", 16)) env[n++] = *e;
    env[n++] = libs;
    env[n] = NULL;
    const pid_t pid = spawn(program.s, 3, fdmap, &inh, argv, env);
    if (in >= 0) close(in);
    if (out >= 0) close(out);
    alog("nbt-snow-rain: pid %d%s", (int)pid, pid < 0 ? " (not started)" : "");
#endif
}
int falling() {                       // what is to fall now
    if (g_weather < 2) return g_weather == 1 ? kRain : kSnow;
    if (g_wiping) g_wetMs = nowMs() | 1u;
    if (g_temp == kNoTemp || !g_wetMs || since(g_wetMs, kWetMs)) { g_wetMs = 0; return kNothing; }
    return g_temp <= 10 ? kSnow : kRain;          // up to 1.0 degrees
}
void tell() {
    g_want.kind = falling();
    g_want.ms = nowMs();
    sky::put(g_want);
}
void talk() {
    if (!get(g_status)) { if (access(kStatusFile, F_OK) != 0) g_status = Status(); }
    if (alive()) g_firstMs = 0;
    if (g_want.on || alive()) tell();             // also the last word: off
    if (g_want.on && !alive() && nowMs() >= kBootMs && (!g_startedMs || since(g_startedMs, kStartMs))) startProgram();
}

// ---- the page ----
unsigned short g_now[kLastModel + 1];
void line(int model, int text) {                  // only what has changed is sent
    if (g_now[model] == text) return;
    g_now[model] = (unsigned short)text;
    g_app->updateModel(model, bmw::TextID(text));
}
int within(int v, int n) { return v < 0 || v >= n ? 0 : v; }
void draw() {
    if (!g_page) return;
    const bool on = g_want.on != 0;
    line(kNowRow, kTNow + (!on ? (g_halted ? kNowHalted : kNowOff) : alive() ? within(g_status.state, kStates) :
                           g_firstMs && since(g_firstMs, 8000) ? (int)kNowNoProgram : (int)kStarting));
    line(kWeatherRow, kTWeather + g_weather);
    line(kAmountRow, kTAmount + g_want.amount);
    line(kTextRow, kTText + g_want.full);
    line(kDrivingRow, kTDriving + g_want.whileDriving);
    line(kPaceRow, kTPace + (on && alive() && g_status.state == kFalling ? within(g_status.perSecond, 31) : 0));
}
void showTick() { g_app->updateModel(kSwitchTick, g_want.on != 0); }

struct TickRunnable { void** vptr; };
TickRunnable g_tick;
void* g_tickVtbl[5];                  // bmw::Runnable's: [offset to top, typeinfo, ~D1, ~D0, run]
void runNoop(void*) {}
void tickRun(void*) {
    g_ticking = false;
    if (!g_app) return;               // destroyed
    talk();
    draw();
    if (!g_page && !g_want.on && !alive()) return;      // started again by the page
    g_ticking = true;
    g_app->post(reinterpret_cast<bmw::Runnable*>(&g_tick), kTickMs);
}
void startTick(unsigned ms) {
    if (g_ticking || !g_app) return;
    if (!g_tick.vptr) {
        void** base = reinterpret_cast<void**>(sym("_ZTVN3bmw8RunnableE"));
        if (base) memcpy(g_tickVtbl, base, sizeof g_tickVtbl);
        g_tickVtbl[2] = g_tickVtbl[3] = reinterpret_cast<void*>(&runNoop);
        g_tickVtbl[4] = reinterpret_cast<void*>(&tickRun);
        g_tick.vptr = g_tickVtbl + 2;
    }
    g_ticking = true;
    g_app->post(reinterpret_cast<bmw::Runnable*>(&g_tick), ms);
}

// ---- the car, by iDrive ----
typedef bmw::BasicString<unsigned short> Wide;
// The number behind the colon of {"name":<n>}, times ten; otherwise if there is none.
int tenths(const char* name, const Wide& value, int otherwise) {
    char s[160];
    size_t n = 0;
    const unsigned short* p = value.raw();
    while (p && p[n] && n < sizeof s - 1) { s[n] = p[n] < 0x80 ? (char)p[n] : '?'; ++n; }
    s[n] = 0;
    static int logged = 0;
    if (logged < 300) { ++logged; alog("CDS %s = '%s'", name, s); }
    const char* c = strchr(s, ':');
    if (!c) return otherwise;
    char* end = NULL;
    const double v = strtod(c + 1, &end);
    return end == c + 1 || !(v > -1000 && v < 1000) ? otherwise : (int)(v * 10 + (v < 0 ? -.5 : .5));
}
bool onGear(void*, const Wide& v) {
    const int gear = tenths("gear", v, 0) / 10;
    if (gear > 0 && gear < 15) { g_want.gear = gear; if (g_want.on) tell(); }          // 0 and 15 say nothing
    return true;
}
bool onPark(void*, const Wide& v) { g_want.pdc = tenths("PDC", v, -10) / 10; if (g_want.on) tell(); return true; }
bool onSpeed(void*, const Wide& v) {
    char s[160];
    size_t n = 0;
    for (const unsigned short* p = v.raw(); p && p[n] && n < sizeof s - 1; ++n) s[n] = (char)p[n];
    s[n] = 0;
    const char* c = strchr(s, ':');
    const int speed = c && c[1] >= '0' && c[1] <= '9' ? atoi(c + 1) : kUnknown;
    static bool said = false;
    if (!said) { said = true; alog("CDS speed = '%s'", s); }
    g_want.speed = speed > 400 ? kUnknown : speed;
    return true;
}
bool onTemp(void*, const Wide& v) { g_temp = tenths("outside", v, kNoTemp); return true; }
bool onWiper(void*, const Wide& v) { g_wiping = tenths("wiper", v, 0) > 0; return true; }
void watch(const char* name, unsigned number, bool (*fn)(void*, const Wide&)) {
    bmw::BasicString<char> prop(name);
    bmw::CdsDelegate d;
    d.object = g_app;
    d.stub = fn;
    g_app->cdsAddPropertyChangedEventHandler(prop, number, d);
}

// ---- iDrive's calls ----
bool onFocus(void*, const bmw::Parcel& p) {
    p.readBool(g_page);
    if (!g_page) return true;
    memset(g_now, 0, sizeof g_now);                                // everything is sent again
    draw();
    showTick();
    startTick(20);
    return true;
}
void changed() { if (g_want.on) tell(); draw(); }
bool onSwitch(void*, const bmw::Parcel&) {
    g_want.on = !g_want.on;
    keep("falling", g_want.on != 0);
    if (g_want.on) { g_halted = false; drop("trying"); g_startedMs = g_firstMs = 0; }
    alog("switch: %s", g_want.on ? "on" : "off");
    tell();                                       // also to a program that has only just been started
    talk();
    draw();
    showTick();
    startTick(20);
    return true;
}
bool onWeather(void*, const bmw::Parcel&) {
    g_weather = (g_weather + 1) % 3;
    keep("weather.rain", g_weather == 1);
    keep("weather.auto", g_weather == 2);
    changed();
    return true;
}
bool onAmount(void*, const bmw::Parcel&) {
    g_want.amount = (g_want.amount + 1) % kAmounts;
    keep("amount.light", g_want.amount == kLight);
    keep("amount.heavy", g_want.amount == kHeavy);
    changed();
    return true;
}
bool onText(void*, const bmw::Parcel&) { g_want.full = !g_want.full; keep("text.full", g_want.full != 0); changed(); return true; }
bool onDriving(void*, const bmw::Parcel&) { g_want.whileDriving = !g_want.whileDriving; keep("driving.shown", g_want.whileDriving != 0); changed(); return true; }

void choices() {
    g_weather = exists("weather.auto") ? 2 : exists("weather.rain") ? 1 : 0;
    g_want.amount = exists("amount.light") ? kLight : exists("amount.heavy") ? kHeavy : kNormal;
    g_want.full = exists("text.full");
    g_want.whileDriving = exists("driving.shown");
    g_want.on = exists("falling");
    int tries = 0;
    if (FILE* f = fopen(Path("trying").s, "r")) { if (fscanf(f, "%d", &tries) != 1) tries = 0; fclose(f); }
    if (g_want.on && tries >= kTries) {
        alog("the head unit went down %d times in the first minute of snow or rain: switched off", tries);
        g_halted = true;
        g_want.on = 0;
        drop("falling");
        drop("trying");
    }
}
bool nothing(void*, const bmw::Parcel&) { return true; }              // a line of text that is a button, so that iDrive scrolls to it
bool appOnInit(void* self) {
    static const struct { unsigned id, kind; bool (*fn)(void*, const bmw::Parcel&); } kHandlers[] = {
        {kSwitchAction, 0, &onSwitch}, {kWeatherAction, 0, &onWeather}, {kAmountAction, 0, &onAmount}, {kTextAction, 0, &onText},
        {kDrivingAction, 0, &onDriving}, {kPaceAction, 0, &nothing}, {kVersionAction, 0, &nothing}, {kPageState, kHandlerFocus, &onFocus}};
    bmw::PluginApp* app = static_cast<bmw::PluginApp*>(self);
    for (size_t i = 0; i < sizeof kHandlers / sizeof *kHandlers; ++i) {
        bmw::ActionDelegate d;
        d.object = self;
        d.stub = kHandlers[i].fn;
        if (kHandlers[i].kind) app->addHandler(kHandlers[i].id, kHandlers[i].kind, d);
        else app->addHandler(kHandlers[i].id, d);
    }
    const bool ok = reinterpret_cast<OnInitFn>(g_base[2 + kSlotOnInit])(self);
    choices();
    watch("sensors.PDCStatus", 0, &onPark);                        // the numbers as in our Android Auto entry
    watch("driving.gear", 1, &onGear);
    watch("driving.speedActual", 2, &onSpeed);
    watch("sensors.temperatureExterior", 3, &onTemp);
    watch("controls.windshieldWiper", 4, &onWiper);
    drop("loading");                  // iDrive got this far with the app
    alog("onInit -> %d, switch %s", ok ? 1 : 0, g_want.on ? "on" : "off");
    if (g_want.on) startTick(2000);
    return ok;
}

void appOnError(void* self, unsigned code, const void* text) {
    static int logged = 0;            // text is a bmw::BasicString<char>: its one member is the char pointer
    const char* t = text ? *reinterpret_cast<const char* const*>(text) : NULL;
    if (logged < 40) { ++logged; alog("onError %u '%s'", code, t ? t : ""); }
    reinterpret_cast<OnErrorFn>(g_base[2 + kSlotOnError])(self, code, text);
}

void appOnFinalize(void* self) {
    alog("onFinalize");
    g_page = false;
    if (g_want.on || alive()) { const int on = g_want.on; g_want.on = 0; tell(); g_want.on = on; }        // the snow ends with iDrive
    reinterpret_cast<OnFinalizeFn>(g_base[2 + kSlotOnFinalize])(self);
}

bool slotIs(void** vt, int slot, const char* name) {
    void* f = ::sym(name);
    return f && vt[slot] == f;
}

bmw::IPluginApp* createApp(bmw::IDispatcher& dispatcher, const char* name, const bmw::Bundle& params, const bmw::Bundle& config) {
    alog("create(%s) from %s", name ? name : "(null)", dir());
    if (g_app) { alog("already created"); return NULL; }
    if (exists("off")) { alog("switched off by the file off"); return NULL; }
    if (exists("crashed")) { alog("crashed: off until that file is deleted"); return NULL; }
    if (exists("loading")) {
        alog("iDrive went down while this app was loading: off until the file crashed is deleted");
        put("crashed");
        drop("loading");
        return NULL;
    }
    if (!put("loading")) { alog("cannot write to the folder, so there is no guard: not created"); return NULL; }
    void* mem = ::operator new(bmw::kPluginAppStorage, std::nothrow);
    if (!mem) { drop("loading"); return NULL; }
    memset(mem, 0, bmw::kPluginAppStorage);
    bmw::PluginApp* app = new (mem) bmw::PluginApp(dispatcher, bmw::BasicString<char>(name ? name : "NbtSnowRain4"), params, config);
    void** vt = *reinterpret_cast<void***>(app);
    if (!slotIs(vt, kSlotOnError, "_ZN3bmw9PluginApp7onErrorEjRKNS_11BasicStringIcEE") ||
        !slotIs(vt, kSlotOnInit, "_ZN3bmw9PluginApp6onInitEv") ||
        !slotIs(vt, kSlotOnFinalize, "_ZN3bmw9PluginApp10onFinalizeEv")) {
        alog("another iDrive software (vtable %p is not as expected): not created", (void*)vt);
        reinterpret_cast<DtorFn>(vt[1])(app);   // the framework's deleting destructor
        drop("loading");
        return NULL;
    }
    memcpy(g_base, vt - 2, sizeof g_base);
    memcpy(g_vtbl, vt - 2, sizeof g_vtbl);
    g_vtbl[2 + kSlotOnError] = reinterpret_cast<void*>(&appOnError);
    g_vtbl[2 + kSlotOnInit] = reinterpret_cast<void*>(&appOnInit);
    g_vtbl[2 + kSlotOnFinalize] = reinterpret_cast<void*>(&appOnFinalize);
    *reinterpret_cast<void***>(app) = g_vtbl + 2;
    g_app = app;
    return reinterpret_cast<bmw::IPluginApp*>(app);
}

void destroyApp(bmw::IPluginApp* app) {
    alog("destroy");
    if (!app) return;
    if (reinterpret_cast<void*>(app) == g_app) g_app = NULL;
    reinterpret_cast<DtorFn>(g_base[2 + 1])(app);
}

}  // namespace

// What iDrive looks up with dlsym. Layout as BMW's libSecurityMenu.so on iDrive 4.
extern "C" {
struct NbtPluginAppInfo4 {
    uint16_t versionMajor;
    uint16_t versionMinor;
    const char* name;
    const char* vendor;
    bmw::IPluginApp* (*create)(bmw::IDispatcher&, const char*, const bmw::Bundle&, const bmw::Bundle&);
    void (*destroy)(bmw::IPluginApp*);
};
__attribute__((visibility("default"))) NbtPluginAppInfo4 pluginAppInfo = {1, 0, "NbtSnowRain4", "NBT-AAD", &createApp, &destroyApp};
}
