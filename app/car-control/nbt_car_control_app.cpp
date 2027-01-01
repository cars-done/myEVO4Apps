// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// libNbtCarControl4.so - four entries under Vehicle information (iDrive 4, NBT Evo): Exhaust flap, xDrive, Engine tuning and Diesel
// particulate filter. Each has the connection test behind it.
//
// It is one plug-in app like Car Info (../car-info/nbt_car_info_app.cpp says how), with four <pluginApp> blocks in its page file, as BMW's
// own SecurityMenu has them. It only shows pages and takes presses. All talk with the car's control units is done by the program
// nbt-car-control beside it, which this app starts when a page is opened (src/main.cpp). The two tell each other what they have to through
// two files in RAM (src/shared.hpp).
//
// Pages (NbtCarControl4.xml, made by make_control_pages.py): 11 flap, 12 xDrive, 13 engine tuning, 14 filter (pictures): the entries' own ones,
// opened by iDrive. 21 to 24: the connection test, once for each entry. It is opened with a focusEvent from the tick; iDrive takes each about
// 11 times until its next start, so there are 40 for each. An entry that the owner did not choose has no block in the page file.
//
// Files in the app's own folder:
//   on       put there by hand: without it there is no app
//   loading  there from the app's creation to the end of its onInit
//   showing  there during the first 5 s in which a page is ever shown; then the file proven stays instead
//   crashed  loading or showing was still there at the next start: no app until this file is deleted
//   tune.1 to tune.3 (MHD, BM3, MGFlasher), flap.electric: the owner's choices.   test.passed, gateway: see src/main.cpp
// Log: /dev/shmem/nbt-car-control-menu.log (RAM, at most 64 KiB); the program's: /dev/shmem/nbt-car-control.log (at most 512 KiB).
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

#include "car_control_pages.h"
#include "shared.hpp"
#include "units.hpp"

#ifndef CAR_CONTROL_HOST_TEST   // the host test brings a stand-in framework of its own
namespace bmw {
class IDispatcher;
class Bundle;
void bmw_free(void* data);
class Parcel {                   // five words; its destructor is not in the framework, so it is written out here as in BMW's plug-ins
public:
    explicit Parcel(bool value);
    ~Parcel() { if (m_data) bmw_free(m_data); }
    void readBool(bool& value) const;
private:
    Parcel(const Parcel&);
    void operator=(const Parcel&);
    void* m_data;
    unsigned m_storage[7];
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
class ImageID {                  // a picture of the app's own files; two words, as TextID
public:
    explicit ImageID(unsigned id);
private:
    unsigned m_storage[4];
};
template <typename R, typename A1, typename A2, typename A3, typename A4>
struct Delegate {
    void* object;
    R (*stub)(void* object, A1 a1);
};
typedef Delegate<bool, const Parcel&, void, void, void> ActionDelegate;
const size_t kPluginAppStorage = 0x400;   // the constructor writes up to +0x130
class PluginApp {
public:
    PluginApp(IDispatcher& dispatcher, BasicString<char> name, const Bundle& params, const Bundle& config);
    void addHandler(unsigned actionId, const ActionDelegate& handler);
    void addHandler(unsigned id, unsigned kind, const ActionDelegate& handler);   // kind 1: FOCUS of a state
    void triggerEvent(unsigned eventId);
    void setProperty(unsigned componentId, unsigned property, const Parcel& value);
    void updateModel(unsigned modelId, const TextID& text);
    void updateModel(unsigned modelId, const ImageID& image);
    void post(Runnable* runnable, unsigned delayMs);
private:
    unsigned char m_storage[kPluginAppStorage];
};
}  // namespace bmw
#endif
#ifdef CAR_CONTROL_HOST_TEST
void* carControlTestSym(const char* name);
uint32_t carControlTestMs();
void carControlTestRun();
#else
#include <spawn.h>
extern char** environ;
#endif
#ifndef CAR_CONTROL_LOG
#define CAR_CONTROL_LOG "/dev/shmem/nbt-car-control-menu.log"
#endif

namespace {
using namespace control;

enum { kSlotOnError = 19, kSlotOnInit = 20, kSlotOnFinalize = 21, kVtblSlots = 28 };
typedef bool (*OnInitFn)(void*);
typedef void (*OnErrorFn)(void*, unsigned, const void*);
typedef void (*OnFinalizeFn)(void*);
typedef void (*DtorFn)(void*);
enum { kEntries = 8, kFirstState = 11, kFirstTest = 21 };       // hmiStates: the entries' own pages, and the connection test of each
const unsigned kHandlerFocus = 1, kTickMs = 100, kEvUses = 10;
const int kPerTick = 16;              // changed pictures sent to iDrive in one tick
const uint32_t kProofMs = 5000, kConfirmMs = 6000, kBurnReadMs = 30000, kBurnToldMs = 10000, kStartMs = 5000;

void* g_base[kVtblSlots + 2];
void* g_vtbl[kVtblSlots + 2];
bmw::PluginApp* g_app = NULL;
int g_state = 0;                      // the hmiState of ours that iDrive shows; 0: none
int g_page = kPageNone;               // what it is, as in shared.hpp
int g_open = -1;                      // the entry whose connection test is to be opened by the next tick
unsigned g_used[kEntries];            // focusEvents used up
bool g_ticking = false;
uint32_t g_shownMs = 0;               // when a page first came up; 0: proven or not yet

uint32_t nowMs() {
#ifdef CAR_CONTROL_HOST_TEST
    return carControlTestMs();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000);
#endif
}
bool since(uint32_t then, uint32_t ms) { return (int32_t)(nowMs() - then) >= (int32_t)ms; }

void* sym(const char* name) {
#ifdef CAR_CONTROL_HOST_TEST
    return carControlTestSym(name);
#else
    return dlsym(RTLD_DEFAULT, name);
#endif
}

void alog(const char* fmt, ...) {
    struct stat st;
    if (stat(CAR_CONTROL_LOG, &st) == 0 && st.st_size > 64 * 1024) unlink(CAR_CONTROL_LOG);
    const int fd = open(CAR_CONTROL_LOG, O_WRONLY | O_CREAT | O_APPEND, 0644);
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
        snprintf(d, sizeof d, "%s/x", getenv("CAR_CONTROL_DIR"));
#else
        snprintf(d, sizeof d, "%s", dladdr(reinterpret_cast<void*>(&dir), &info) && info.dli_fname ? info.dli_fname : "");
#endif
        char* slash = strrchr(d, '/');
        if (slash) *slash = 0;
        else snprintf(d, sizeof d, "/var/opt/hmi/data/rw/Plugins/NbtCarControl4");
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

// ---- the program beside us ----
Status g_status;                      // what it told last
Want g_wish;                          // what we tell it
uint32_t g_startedMs = 0, g_firstMs = 0;      // the last start; the first one without a sign of life since
uint32_t g_confirmMs = 0;             // rear-wheel drive or the burn-off was pressed once
uint32_t g_burnMs = 0;                // what came of the button for a burn-off is shown since then
int g_burnWhy = kFine;                // known here already; kFine: the program tells

bool alive() { return g_status.ms && fresh(g_status.ms, nowMs()); }
bool busy() { return g_wish.seq != g_status.v[sDone]; }

void startProgram() {
    g_startedMs = nowMs() | 1u;
    if (!g_firstMs) g_firstMs = g_startedMs;
#ifdef CAR_CONTROL_HOST_TEST
    carControlTestRun();
#else
    static const char kLog[] = "/dev/shmem/nbt-car-control.log";
    struct stat st;
    if (stat(kLog, &st) == 0 && st.st_size > 512 * 1024) unlink(kLog);
    const Path program("nbt-car-control");
    chmod(program.s, 0755);
    char* argv[] = {const_cast<char*>(program.s), const_cast<char*>(dir()), NULL};
    const int in = open("/dev/null", O_RDONLY), out = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
    int fdmap[3] = {in, out >= 0 ? out : in, out >= 0 ? out : in};
    struct inheritance inh;
    memset(&inh, 0, sizeof inh);
    inh.flags = SPAWN_SETGROUP | SPAWN_SETSIGDEF | SPAWN_NOZOMBIE;      // iDrive does not wait for its end, so nothing of it may stay
    inh.pgroup = SPAWN_NEWPGROUP;     // not in iDrive's process group
    sigfillset(&inh.sigdefault);
    const pid_t pid = spawn(program.s, 3, fdmap, &inh, argv, environ);
    if (in >= 0) close(in);
    if (out >= 0) close(out);
    alog("nbt-car-control: pid %d%s", (int)pid, pid < 0 ? " (not started)" : "");
#endif
}
void talk() {
    Status s;
    if (get(s)) g_status = s;
    else if (access(kStatusFile, F_OK) != 0) {                     // the program has ended: nothing is held, nothing is known
        g_status = Status();
        g_status.v[sDone] = g_wish.seq;
    }
    if (alive()) g_firstMs = 0;
    else if (!g_startedMs || since(g_startedMs, kStartMs)) startProgram();
    g_wish.page = g_page;
    g_wish.ms = nowMs();
    put(g_wish);
}
// A press goes out only while the program is there and has done the one before: none waits, none is sent twice.
bool command(int what, int value = 0) {
    if (!alive() || busy()) { alog("press %d: %s", what, alive() ? "still busy" : "the program is not there"); return false; }
    ++g_wish.seq;
    g_wish.command = what;
    g_wish.value = value;
    g_wish.pressMs = nowMs();
    alog("press %d %d", what, value);
    talk();
    return true;
}

// ---- texts and pictures: only what has changed is sent ----
unsigned short g_now[kLastModel + 1];
int g_left = 0;                       // how many more pictures this tick may send
int g_sentHere = 0;                   // pictures sent since the page was opened, for the log

void line(int model, int text) {
    if (g_now[model] == text) return;
    g_now[model] = (unsigned short)text;
    g_app->updateModel(model, bmw::TextID(text));
}
int within(int v, int n) { return v < 0 || v >= n ? 0 : v; }
// A place is made visible and enabled before it gets its first picture, as BMW's own plug-in does each time.
// The image's number is that of its model + 1 (../car-info/make_pages.py, place).
void reveal(int model) {
    enum { kEnabled = 1, kVisible = 3 };
    g_app->setProperty(model + 1, kVisible, bmw::Parcel(true));
    g_app->setProperty(model + 1, kEnabled, bmw::Parcel(true));
}

void show(int model, int picture) {
    if (g_now[model] == picture || g_left <= 0) return;      // what is left over comes with the next tick
    --g_left;
    if (!g_now[model]) reveal(model);
    g_now[model] = (unsigned short)picture;
    ++g_sentHere;
    g_app->updateModel(model, bmw::ImageID(picture));
}
// Right-aligned, a dash for no value. With cells for an even count too (the middle of a ring) it is centred: the other set of cells is then empty.
void showNumber(const Number& c, int value) {
    int glyph[8], n = 0;
    if (value == kUnknown) glyph[n++] = kGlyphDash;
    else {
        char s[12];
        snprintf(s, sizeof s, "%d", value);
        for (const char* p = s; *p && n < 8; ++p) glyph[n++] = *p == '-' ? (int)kGlyphMinus : *p - '0';
        if (n > (c.nEven > c.nOdd ? c.nEven : c.nOdd)) { glyph[0] = kGlyphDash; n = 1; }
    }
    for (int row = 0; row < 2; ++row) {
        const unsigned short* at = row ? c.even : c.odd;
        const int cells = row ? c.nEven : c.nOdd, first = c.nEven ? (cells - n) / 2 : cells - n;
        const bool here = !c.nEven || (n & 1) != row;
        for (int i = 0; i < cells; ++i) show(at[i], here && i >= first && i < first + n ? c.glyphs[0][glyph[i - first]] : kBlank);
    }
}

// value: times 10 for one cell behind the point, times 100 for two. Without a value there are dashes, or nothing
void showDecimal(const Number& whole, const Number& part, int value, bool dashes = true) {
    int scale = 1;
    for (int i = 0; i < part.nOdd; ++i) scale *= 10;
    int size = value < 0 ? -value : value, front[8], n = 0;
    if (value != kUnknown) {
        char s[16];
        snprintf(s, sizeof s, "%s%d", value < 0 ? "-" : "", size / scale);
        for (const char* p = s; *p && n < 8; ++p) front[n++] = *p == '-' ? (int)kGlyphMinus : *p - '0';
    }
    const bool dash = !n || n > whole.nOdd, none = !n && !dashes;
    if (dash) { front[0] = kGlyphDash; n = 1; }
    for (int i = 0; i < whole.nOdd; ++i) show(whole.odd[i], !none && i >= whole.nOdd - n ? whole.glyphs[0][front[i - (whole.nOdd - n)]] : kBlank);
    for (int i = part.nOdd - 1; i >= 0; --i, size /= 10) show(part.odd[i], none ? (int)kBlank : part.glyphs[0][dash ? (int)kGlyphDash : size % 10]);
}
void showGauge(const Gauge& g, int value, int from, int to) {
    const int steps = g.blocks * g.per;
    int lit = value == kUnknown || value <= from ? 0 : value >= to ? steps : ((value - from) * steps + (to - from) / 2) / (to - from);
    for (int b = 0; b < g.blocks; ++b, lit -= g.per) show(g.at[b], g.pic[0][b * (g.per + 1) + (lit < 0 ? 0 : lit > g.per ? g.per : lit)]);
}

void lay(const unsigned short* p, bool on) { show(p[0], on ? p[1] : kBlank); }     // over the page's large picture

int link() {
    const int* v = g_status.v;
    return kTLink + (!alive() ? g_firstMs && since(g_firstMs, 8000) ? 7 : 0 : v[sWay] == kConnecting ? 1 : v[sWay] == kNoWay ? 2 :
                     !v[sIndex] ? 3 : v[sEngine] == kUnknownEngine ? 4 : v[sPassed] ? 6 : 5);
}
void drawFilter(const int* v) {
    const bool other = v[sIndex] && !isDiesel(v[sEngine]);
    const bool some = alive() && !other;
    const int way = link() - kTLink;
    const bool pressed = g_burnMs && alive() && g_burnWhy == kFine && busy();
    if (pressed) g_burnMs = nowMs() | 1u;
    if (g_burnMs && since(g_burnMs, kBurnToldMs)) g_burnMs = 0;
    const int asked = !alive() ? -1 : g_confirmMs ? (int)kFine : !g_burnMs ? -1 : pressed ? (int)kWorking : g_burnWhy != kFine ? g_burnWhy : v[sBurnWhy] > kFine && v[sBurnWhy] < kWhys ? v[sBurnWhy] : (int)kWorking;
    show(kFilterWord[0], asked >= 0 ? kBurnWord[asked] : kFilterWord[1 + (way == 2 || way == 3 || way == 7 ? 8 : other ? 7 : some ? within(v[sFilter], 7) : 0)]);
    lay(kBurnPanel, asked == kFine);
    const int soot = some ? v[sSoot10] : kUnknown;
    lay(kFilterGlow, some && v[sFilter] == kFilterBurning);
    showNumber(kSootWhole, soot == kUnknown ? kUnknown : soot / 10);
    showNumber(kSootTenth, soot == kUnknown ? kUnknown : soot % 10);
    showGauge(kSootBar, soot, 0, 400);                                             // 0 to 40 g
    showNumber(kExhaustNumber, some ? v[sExhaust] : kUnknown);
    showNumber(kPressureNumber, some ? v[sPressure] : kUnknown);
    showNumber(kSinceNumber, some ? v[sSinceKm] : kUnknown);
    showNumber(kAverageNumber, some ? v[sAverageKm] : kUnknown);
    showNumber(kCountNumber, some ? v[sCount] : kUnknown);
}
// The other pages: for diesels and most petrol engines; the gearbox tells its own values, whatever the engine. Without a connection, or with another engine, none of the values counts.
bool petrol() { return g_status.v[sIndex] && tellsPetrol(g_status.v[sIndex]); }
bool fits() { return isDiesel(g_status.v[sEngine]) || petrol() || (g_page == kPageGearbox && g_status.v[sEngine] != kUnknownEngine); }
int value(int field) { return alive() && g_status.v[sIndex] && fits() ? g_status.v[field] : kUnknown; }
void drawWord(const unsigned short* word, int first, int last) {
    const int* v = g_status.v;
    const int way = link() - kTLink;
    bool some = false;
    for (int i = first; i <= last; ++i) some = some || value(i) != kUnknown;
    show(word[0], word[1 + (way == 2 || way == 3 || way == 7 ? 3 : alive() && v[sIndex] && !fits() ? 2 : some ? 1 : 0)]);
}
// All names of a page are in the picture below its numbers; the diesel's is there from the start
void drawGround(const unsigned short* ground, bool other) {
    if (other || g_now[ground[0]]) show(ground[0], ground[other ? 2 : 1]);
}
int bar100(int mbar) { return mbar == kUnknown ? kUnknown : (mbar + (mbar < 0 ? -5 : 5)) / 10; }      // mbar to hundredths of a bar
void drawTurbo() {
    const bool other = petrol();                           // another scale, and the boost control instead of the turbo's speed
    drawWord(kTurboWord, sBoost, sCooled);
    drawGround(kTurboGround, other);
    showGauge(kTurboRing, value(sBoost), 0, other ? 2000 : 3000);
    showDecimal(kTurboDial, kTurboDialPart, bar100(value(sBoost)));
    showDecimal(kBoostWant, kBoostWantPart, bar100(value(sBoostWant)));
    const int turns = value(sTurboRpm);                    // in thousands: the last digits of the whole number only flicker
    showDecimal(kTurboRpm, kTurboRpmPart, other ? value(sBoostDrive10) : turns == kUnknown ? kUnknown : (turns + 50) / 100);
    showNumber(kAirMass, value(sAirMass));
    showNumber(kIntake, value(sIntake));
    showNumber(kCooled, value(sCooled));
}
void drawInjection() {
    // Petrol: another scale, and lambda and its correction instead of the cylinders
    const bool other = petrol();
    drawWord(kInjectionWord, sRail, sMixLearned100);
    drawGround(kInjectionGround, other);
    showGauge(kInjectionRing, value(sRail), 0, other ? 400 : 2500);
    showNumber(kInjectionDial, value(sRail));
    showNumber(kRailWant, value(sRailWant));
    showDecimal(kQuantity, kQuantityPart, value(sQuantity10));
    showNumber(kFuelTemp, value(sFuelTemp));
    static const Number* const kCylinders[6][2] = {{&kCylinder1, &kCylinder1Part}, {&kCylinder2, &kCylinder2Part}, {&kCylinder3, &kCylinder3Part},
                                                   {&kCylinder4, &kCylinder4Part}, {&kCylinder5, &kCylinder5Part}, {&kCylinder6, &kCylinder6Part}};
    static const int kPetrolFields[] = {sLambda100, sLambdaWant100, 0, 0, sMix100, sMixLearned100};
    for (int i = 0; i < 6; ++i) {
        const int field = other ? kPetrolFields[i] : sCylinder100 + i;
        showDecimal(*kCylinders[i][0], *kCylinders[i][1], field ? value(field) : (int)kUnknown, other ? field != 0 : i < 4);
    }
    lay(kLastCylinders, !other && value(sCylinder100 + 4) != kUnknown);
}
void drawBattery() {
    drawWord(kBatteryWord, sVolt10, sAlternator);
    showGauge(kBatteryRing, value(sVolt10), 80, 160);
    showDecimal(kBatteryDial, kBatteryDialPart, value(sVolt10));
    showDecimal(kAmpere, kAmperePart, value(sAmpere10));
    showNumber(kBatteryTemp, value(sBatteryTemp));
    showNumber(kOutsideTemp, value(sOutsideTemp));
    showNumber(kAlternator, value(sAlternator));
    showNumber(kLoad, value(sLoad));
}
void drawGearbox() {
    drawWord(kGearboxWord, sGearboxOil, sClutch);
    showGauge(kGearboxRing, value(sGearboxOil), 0, 150);
    showNumber(kGearboxDial, value(sGearboxOil));
    show(kClutch[0], kClutch[1 + (value(sClutch) == kUnknown ? 0 : 1 + within(value(sClutch), 3))]);
}
void draw() {
    const int* v = g_status.v;
    const bool here = alive();
    const int waiting = here && busy() ? (int)kWorking : -1;
    if (g_confirmMs && since(g_confirmMs, g_page == kPageFilter ? kBurnReadMs : kConfirmMs)) g_confirmMs = 0;
    g_left = kPerTick;
    switch (g_page) {
        case kPageFlap: {
            const bool mhd = g_wish.tune == kMhd;
            line(kOpenTestFlapRow, link());
            line(kFlapRow, kTFlap + (v[sFlap] == kCarDecides && v[sIndex] && v[sFlapKind] == kNoFlap && !mhd ? 3 : within(v[sFlap], 3)));
            line(kFlapWhyRow, kTWhy + within(waiting >= 0 ? waiting : v[sFlapWhy], kWhys));
            lay(kFlapOpened, here && v[sFlap] == kHeldOpen);
            lay(kFlapClosed, here && v[sFlap] == kHeldClosed);
            line(kFlapTypeRow, kTFlapType + (v[sIndex] && (v[sFlapKind] != kFlapBoth || mhd) ? 2 : g_wish.flapType == kElectric ? 1 : 0));
            line(kSoundRow, kTSound + (v[sIndex] && v[sFlapKind] != kFlapPercent ? 3 : v[sSound] == 1 ? 0 : v[sSound] == 0 ? 1 : 2));
            break;
        }
        case kPageDrive:
            line(kOpenTestDriveRow, link());
            line(kDriveRow, kTDrive + (here ? within(v[sDrive], 5) : 0));
            line(kDriveWhyRow, kTWhy + within(waiting >= 0 ? waiting : v[sDriveWhy], kWhys));
            line(kDriveRearRow, kTDriveRear + (g_confirmMs ? 1 : 0));
            break;
        case kPageTune:
            line(kOpenTestTuneRow, link());
            line(kTuneRow, kTTune + within(g_wish.tune, kTunes));
            line(kMapRow, kTMap + within(v[sMap], 6));
            show(kMapNumber[0], kMapNumber[1 + (here ? within(v[sMap], 6) : 0)]);
            line(kTuneWhyRow, kTWhy + within(waiting >= 0 ? waiting : v[sTuneWhy], kWhys));
            line(kSetMap5Row, kTSetMap + (g_wish.tune == kMgFlasher ? 4 : 5));
            line(kBurblesRow, kTBurbles + (g_wish.tune != kMgFlasher ? 7 : v[sBurbles] == kUnknown ? 0 : 1 + within(v[sBurbles], 6)));
            line(kCoolingRow, kTCooling + (g_wish.tune != kMgFlasher && g_wish.tune != kMhd ? 3 : v[sCooling] == kUnknown ? 0 : 1 + within(v[sCooling], 2)));
            break;
        case kPageFilter: drawFilter(v); break;
        case kPageTurbo: drawTurbo(); break;
        case kPageInjection: drawInjection(); break;
        case kPageBattery: drawBattery(); break;
        case kPageGearbox: drawGearbox(); break;
        case kPageTest: {
            static const int kSteps[] = {kTStepEngine, kTStepRepeat, kTStepRefusal, kTStepSpeed, kTStepBrakes, kTStepCase, kTStepGearbox};
            const unsigned short* row = kTestRows[g_state - kFirstTest];
            line(row[0], kTTestStart + (waiting >= 0 || v[sTest] == kTesting ? 1 : 0));
            line(row[1], kTTestResult + within(v[sTest], 4));
            for (int i = 0; i < 7; ++i) line(row[2 + i], kSteps[i] + within(v[sStepEngine + i], 4));
            line(row[9], kTEngine + within(v[sEngine], kFamilies));
            break;
        }
    }
}

// ---- the tick: only while one of our pages is shown ----
struct TickRunnable { void** vptr; };
TickRunnable g_tick;
void* g_tickVtbl[5];                  // bmw::Runnable's: [offset to top, typeinfo, ~D1, ~D0, run]
void runNoop(void*) {}

void tick() {
    if (g_open >= 0) {
        unsigned& used = g_used[g_open];
        if (used < kEventN * kEvUses) g_app->triggerEvent(kEvent1 + g_open * kEventN + used++ / kEvUses);
        else alog("page %d: its events are used up until iDrive's next start", kFirstTest + g_open);
        g_open = -1;
    }
    if (g_shownMs && since(g_shownMs, kProofMs)) {        // iDrive has lived with a page
        g_shownMs = 0;
        put("proven");
        drop("showing");
        alog("the pages are proven on this iDrive");
    }
    talk();                           // also that no page is shown any more
    if (g_page != kPageNone) draw();
}
void tickRun(void*) {
    g_ticking = false;
    if (!g_app) return;               // destroyed
    tick();
    if (g_page == kPageNone && g_open < 0 && !g_shownMs) return;    // started again by the next focus
    g_ticking = true;
    g_app->post(reinterpret_cast<bmw::Runnable*>(&g_tick), kTickMs);
}
void startTick() {
    if (g_ticking || !g_app) return;
    if (!g_tick.vptr) {
        void** base = reinterpret_cast<void**>(sym("_ZTVN3bmw8RunnableE"));
        if (base) memcpy(g_tickVtbl, base, sizeof g_tickVtbl);
        g_tickVtbl[2] = g_tickVtbl[3] = reinterpret_cast<void*>(&runNoop);
        g_tickVtbl[4] = reinterpret_cast<void*>(&tickRun);
        g_tick.vptr = g_tickVtbl + 2;
    }
    g_ticking = true;
    g_app->post(reinterpret_cast<bmw::Runnable*>(&g_tick), 20);
}

// ---- iDrive's calls ----
void onFocus(int state, const bmw::Parcel& p) {
    bool on = false;
    p.readBool(on);
    if (!on) {                                                     // the next page may have come before this one went
        alog("page %d closed, %d pictures sent", state, g_state == state ? g_sentHere : 0);
        if (g_state == state) { g_state = 0; g_page = kPageNone; }
        return;
    }
    g_state = state;
    g_page = state >= kFirstTest ? (int)kPageTest : kPageFlap + state - kFirstState;
    g_confirmMs = g_burnMs = 0;
    memset(g_now, 0, sizeof g_now);                                // everything is sent again
    g_sentHere = 0;
    if (!g_shownMs && !exists("proven") && put("showing")) g_shownMs = nowMs() | 1u;
    alog("page %d", state);
    startTick();
}
template <int state> bool focus(void*, const bmw::Parcel& p) { onFocus(state, p); return true; }
template <int entry> bool openTest(void*, const bmw::Parcel&) { g_open = entry; startTick(); return true; }
template <int what, int value> bool press(void*, const bmw::Parcel&) { command(what, value); draw(); return true; }
bool nothing(void*, const bmw::Parcel&) { return true; }              // a line of text that is a button, so that iDrive scrolls to it
void keep(const char* file, bool yes) { if (yes) put(file); else drop(file); }
bool onFlapType(void*, const bmw::Parcel&) {
    if (g_status.v[sFlap] != kCarDecides) return true;             // not while one is held
    g_wish.flapType = g_wish.flapType == kElectric ? kVacuum : kElectric;
    keep("flap.electric", g_wish.flapType == kElectric);
    draw();
    return true;
}
bool onSound(void*, const bmw::Parcel&) {
    const int now = g_status.v[sSound];
    if (now == 0 || now == 1) command(kSound, !now);
    draw();
    return true;
}
bool onRear(void*, const bmw::Parcel&) {
    if (g_confirmMs && !since(g_confirmMs, kConfirmMs)) { g_confirmMs = 0; command(kRearWheels); }
    else if (alive() && !busy()) g_confirmMs = nowMs() | 1u;
    draw();
    return true;
}
bool onBurnOff(void*, const bmw::Parcel&) {
    const int* v = g_status.v;
    if (alive() && !busy() && v[sIndex]) {
        g_burnWhy = !isDiesel(v[sEngine]) ? kNotThisCar : !v[sPassed] ? kTestFirst : v[sFilter] == kFilterBurning || v[sFilter] == kFilterAskedFor ? kAlready : kFine;
        if (g_burnWhy != kFine) { g_confirmMs = 0; g_burnMs = nowMs() | 1u; }
        else if (g_confirmMs && !since(g_confirmMs, kBurnReadMs)) { g_confirmMs = 0; if (command(kBurnOff)) g_burnMs = nowMs() | 1u; }
        else { g_burnMs = 0; g_confirmMs = nowMs() | 1u; }
    }
    draw();
    return true;
}
bool onTune(void*, const bmw::Parcel&) {
    if (g_status.v[sFlap] != kCarDecides || (alive() && busy())) return true;
    g_wish.tune = (g_wish.tune + 1) % kTunes;
    static const char* const kFiles[] = {"", "tune.1", "tune.2", "tune.3"};
    for (int i = 1; i < kTunes; ++i) keep(kFiles[i], g_wish.tune == i);
    draw();
    return true;
}
bool onBurbles(void*, const bmw::Parcel&) {
    const int now = g_status.v[sBurbles];
    if (g_wish.tune == kMgFlasher) command(kBurbles, now == kUnknown ? 0 : (now + 1) % 6);
    draw();
    return true;
}
bool onCooling(void*, const bmw::Parcel&) {
    if (g_wish.tune == kMhd || g_wish.tune == kMgFlasher) command(kCooling, g_status.v[sCooling] != 1);
    draw();
    return true;
}

bool appOnInit(void* self) {
    static const struct { unsigned id, kind; bool (*fn)(void*, const bmw::Parcel&); } kHandlers[] = {
        {kOpenTestFlapAction, 0, &openTest<0>}, {kOpenTestDriveAction, 0, &openTest<1>}, {kOpenTestTuneAction, 0, &openTest<2>},
        {kOpenTestFilterAction, 0, &openTest<3>}, {kOpenTestTurboAction, 0, &openTest<4>}, {kOpenTestInjectionAction, 0, &openTest<5>},
        {kOpenTestBatteryAction, 0, &openTest<6>}, {kOpenTestGearboxAction, 0, &openTest<7>},
        {kFlapOpenAction, 0, &press<kFlapOpen, 0>}, {kFlapCloseAction, 0, &press<kFlapClose, 0>}, {kFlapAutoAction, 0, &press<kFlapAuto, 0>},
        {kFlapTypeAction, 0, &onFlapType}, {kSoundAction, 0, &onSound}, {kDriveAllAction, 0, &press<kAllWheels, 0>}, {kDriveRearAction, 0, &onRear}, {kBurnOffAction, 0, &onBurnOff},
        {kTuneAction, 0, &onTune}, {kSetMap1Action, 0, &press<kMap, 1>}, {kSetMap2Action, 0, &press<kMap, 2>}, {kSetMap3Action, 0, &press<kMap, 3>},
        {kSetMap4Action, 0, &press<kMap, 4>}, {kSetMap5Action, 0, &press<kMap, 5>}, {kBurblesAction, 0, &onBurbles}, {kCoolingAction, 0, &onCooling},
        {kTestStartFlapAction, 0, &press<kTest, 0>}, {kTestStartDriveAction, 0, &press<kTest, 0>}, {kTestStartTuneAction, 0, &press<kTest, 0>},
        {kTestStartFilterAction, 0, &press<kTest, 0>}, {kTestStartTurboAction, 0, &press<kTest, 0>}, {kTestStartInjectionAction, 0, &press<kTest, 0>},
        {kTestStartBatteryAction, 0, &press<kTest, 0>}, {kTestStartGearboxAction, 0, &press<kTest, 0>},
        {kFirstState, kHandlerFocus, &focus<kFirstState>}, {kFirstState + 1, kHandlerFocus, &focus<kFirstState + 1>},
        {kFirstState + 2, kHandlerFocus, &focus<kFirstState + 2>}, {kFirstState + 3, kHandlerFocus, &focus<kFirstState + 3>},
        {kFirstState + 4, kHandlerFocus, &focus<kFirstState + 4>}, {kFirstState + 5, kHandlerFocus, &focus<kFirstState + 5>},
        {kFirstState + 6, kHandlerFocus, &focus<kFirstState + 6>}, {kFirstState + 7, kHandlerFocus, &focus<kFirstState + 7>},
        {kFirstTest, kHandlerFocus, &focus<kFirstTest>}, {kFirstTest + 1, kHandlerFocus, &focus<kFirstTest + 1>},
        {kFirstTest + 2, kHandlerFocus, &focus<kFirstTest + 2>}, {kFirstTest + 3, kHandlerFocus, &focus<kFirstTest + 3>},
        {kFirstTest + 4, kHandlerFocus, &focus<kFirstTest + 4>}, {kFirstTest + 5, kHandlerFocus, &focus<kFirstTest + 5>},
        {kFirstTest + 6, kHandlerFocus, &focus<kFirstTest + 6>}, {kFirstTest + 7, kHandlerFocus, &focus<kFirstTest + 7>}};
    bmw::PluginApp* app = static_cast<bmw::PluginApp*>(self);
    for (size_t i = 0; i < sizeof kHandlers / sizeof *kHandlers; ++i) {
        bmw::ActionDelegate d;
        d.object = self;
        d.stub = kHandlers[i].fn;
        if (kHandlers[i].kind) app->addHandler(kHandlers[i].id, kHandlers[i].kind, d);
        else app->addHandler(kHandlers[i].id, d);
    }
    for (size_t i = 0; i < sizeof kIdleActions / sizeof *kIdleActions; ++i) {
        bmw::ActionDelegate d;
        d.object = self;
        d.stub = &nothing;
        app->addHandler(kIdleActions[i], d);
    }
    const bool ok = reinterpret_cast<OnInitFn>(g_base[2 + kSlotOnInit])(self);
    g_wish.seq = (int)(nowMs() & 0xFFFFFF) + 1;                    // not a number the program knows from an iDrive before this one
    g_status.v[sDone] = g_wish.seq;
    g_wish.flapType = exists("flap.electric") ? kElectric : kVacuum;
    g_wish.tune = exists("tune.1") ? kMhd : exists("tune.2") ? kBm3 : exists("tune.3") ? kMgFlasher : kNoTune;
    drop("loading");                  // iDrive got this far with the app
    alog("onInit -> %d", ok ? 1 : 0);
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
    if (g_shownMs) { g_shownMs = 0; drop("showing"); }           // an ordered end is no crash
    g_state = 0;
    g_page = kPageNone;
    reinterpret_cast<OnFinalizeFn>(g_base[2 + kSlotOnFinalize])(self);
}

bool slotIs(void** vt, int slot, const char* name) {
    void* f = ::sym(name);
    return f && vt[slot] == f;
}

bmw::IPluginApp* createApp(bmw::IDispatcher& dispatcher, const char* name, const bmw::Bundle& params, const bmw::Bundle& config) {
    alog("create(%s) from %s", name ? name : "(null)", dir());
    if (g_app) { alog("already created"); return NULL; }
    if (!exists("on")) { alog("no file on: not created"); return NULL; }
    if (exists("crashed")) { alog("crashed: off until that file is deleted"); return NULL; }
    if (exists("loading") || exists("showing")) {
        alog("iDrive went down while this app was %s: off until the file crashed is deleted", exists("loading") ? "loading" : "first shown");
        put("crashed");
        drop("loading");
        drop("showing");
        return NULL;
    }
    if (!put("loading")) { alog("cannot write to the folder, so there is no guard: not created"); return NULL; }
    void* mem = ::operator new(bmw::kPluginAppStorage, std::nothrow);
    if (!mem) { drop("loading"); return NULL; }
    memset(mem, 0, bmw::kPluginAppStorage);
    bmw::PluginApp* app = new (mem) bmw::PluginApp(dispatcher, bmw::BasicString<char>(name ? name : "NbtCarControl4"), params, config);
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
__attribute__((visibility("default"))) NbtPluginAppInfo4 pluginAppInfo = {1, 0, "NbtCarControl4", "NBT-AAD", &createApp, &destroyApp};
}
