// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// libNbtCarInfo4.so - the "Car Info" row under Vehicle information (iDrive 4, NBT Evo): the car's own values on pages of ours.
//
// It is a plug-in app like our Android Auto entry (nbt_aad4_app.cpp says how iDrive 4 loads one): a bmw::PluginApp built by the
// framework's own constructor, with a copy of its vtable in which onInit, onError and onFinalize are ours. It needs
// nothing of Android Auto or CarPlay and works without them. It only reads values: nothing is sent to the car.
//
// Pages (NbtCarInfo4.xml, made by make_pages.py with the pictures and car_info_pages.h): 10 the menu, 11 Performance as dials,
// 12 Performance as bars, 13 Fuel consumption. 11 to 13 have a button column with one button, which opens the other style (13: the dials). The menu's rows and that button
// are raActions; the app answers with a focusEvent, from the tick and not from inside the call, as our other entries do.
// iDrive takes each focusEvent about 11 times until its next start, so there are 40 for each page.
//
// Values: iDrive's car data (CDS), as JSON in UTF-16. The names and forms below are in iDrive 4's own program:
//   engine.RPMSpeed {"RPMSpeed":%hu}  driving.speedActual {"speedActual":%hu}  engine.torque {"torque":%hd}
//   engine.temperature {"temperature":{"engine":%d,"oil":%d}}
//   driving.averageConsumption {"averageConsumption":{"averageConsumption1":%1.1f,"averageConsumption2":%1.1f,"unit":%d}}
//     unit: 1 l/100 km, 2 and 3 mpg, 4 km/l. A value that iDrive does not know itself comes as 4093 or more.
//   engine.consumption {"consumption":%hu}: by its name inside iDrive the injected volume, and in no unit that we know. So it is only written
//     into the log, with engine speed and road speed beside it, until a car's log tells what it counts.
// They are asked for when a page is opened for the first time. Only changes are reported, at most every 200 ms (temperatures 1 s).
// So a value that has been quiet for 2 s is asked for once more while a page is shown. Whether iDrive 4 answers such a
// question was never seen in a car: only if it does (3 answers), a value that stays away for 8 s becomes a dash. A change that comes
// by itself soon after a question is not an answer: an answer brings the same value again, and no question before it was in vain.
//
// Guards, so that this app can never keep iDrive from starting (files in the app's own folder):
//   off      put there by hand: no app
//   loading  there from the app's creation to the end of its onInit
//   showing  there during the first 5 s in which a page of pictures is ever shown; then the file proven stays instead
//   crashed  loading or showing was still there at the next start: no app until this file is deleted
// Its choices: engine.diesel, torque.900. Log: /dev/shmem/nbt-car-info.log (RAM, at most 64 KiB).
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

#include "car_info_pages.h"

#ifndef CAR_INFO_HOST_TEST   // the host test brings a stand-in framework of its own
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
typedef Delegate<bool, const BasicString<unsigned short>&, void, void, void> CdsDelegate;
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
    void cdsAddPropertyChangedEventHandler(BasicString<char>& property, unsigned intervalMs, const CdsDelegate& handler);
    void cdsGetPropertyAsync(BasicString<char>& property, const CdsDelegate& handler);   // the answer: as a change
private:
    unsigned char m_storage[kPluginAppStorage];
};
}  // namespace bmw
#endif
#ifdef CAR_INFO_HOST_TEST
void* carInfoTestSym(const char* name);
uint32_t carInfoTestMs();
#endif
#ifndef CAR_INFO_LOG
#define CAR_INFO_LOG "/dev/shmem/nbt-car-info.log"
#endif

namespace {

enum { kSlotOnError = 19, kSlotOnInit = 20, kSlotOnFinalize = 21, kVtblSlots = 28 };
typedef bool (*OnInitFn)(void*);
typedef void (*OnErrorFn)(void*, unsigned, const void*);
typedef void (*OnFinalizeFn)(void*);
typedef void (*DtorFn)(void*);
enum { kNoPage = 0, kMenu = 10, kDials = 11, kBars = 12, kUsePage = 13 };
const unsigned kHandlerFocus = 1, kTickMs = 100, kEvUses = 10;
const unsigned kEngineRow = 44, kTorqueRow = 45;   // text models of the menu's two choices
const int kNone = -100000;            // no value
const int kPerTick = 16;              // changed pictures sent to iDrive in one tick
const uint32_t kQuietMs = 2000, kGoneMs = 8000, kAnswerMs = 1500, kProofMs = 5000;

void* g_base[kVtblSlots + 2];
void* g_vtbl[kVtblSlots + 2];
bmw::PluginApp* g_app = NULL;
int g_page = kNoPage;                 // the one of ours that iDrive shows
int g_want = kNoPage;                 // to be opened by the next tick
unsigned g_used[3] = {0, 0, 0};       // focusEvents used up: dials, bars, consumption
bool g_ticking = false, g_watching = false;
uint32_t g_shownMs = 0;               // when the first page of pictures ever came up; 0: proven or not yet
bool g_diesel = false, g_nm900 = false;

uint32_t nowMs() {
#ifdef CAR_INFO_HOST_TEST
    return carInfoTestMs();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000);
#endif
}
bool since(uint32_t then, uint32_t ms) { return (int32_t)(nowMs() - then) >= (int32_t)ms; }

void* sym(const char* name) {
#ifdef CAR_INFO_HOST_TEST
    return carInfoTestSym(name);
#else
    return dlsym(RTLD_DEFAULT, name);
#endif
}

void alog(const char* fmt, ...) {
    struct stat st;
    if (stat(CAR_INFO_LOG, &st) == 0 && st.st_size > 64 * 1024) unlink(CAR_INFO_LOG);
    const int fd = open(CAR_INFO_LOG, O_WRONLY | O_CREAT | O_APPEND, 0644);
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
#ifdef CAR_INFO_HOST_TEST
        snprintf(d, sizeof d, "%s/x", getenv("CAR_INFO_DIR"));
#else
        snprintf(d, sizeof d, "%s", dladdr(reinterpret_cast<void*>(&dir), &info) && info.dli_fname ? info.dli_fname : "");
#endif
        char* slash = strrchr(d, '/');
        if (slash) *slash = 0;
        else snprintf(d, sizeof d, "/var/opt/hmi/data/rw/Plugins/NbtCarInfo4");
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

// ---- the car's values ----
struct Feed {                 // one CDS property
    const char* name;
    unsigned intervalMs;
    uint32_t heardMs, askedMs;    // the last value, the last question (0: none)
    int unanswered, answers;      // questions in a row without an answer; answers since one was in vain
    int logged;
    char last[160];               // the last text
};
enum { kFeedRpm, kFeedSpeed, kFeedNm, kFeedTemp, kFeedUse, kFeedInjected, kFeeds };
Feed g_feed[kFeeds] = {{"engine.RPMSpeed", 100, 0, 0, 0, 0, 0, ""}, {"driving.speedActual", 100, 0, 0, 0, 0, 0, ""},
                       {"engine.torque", 100, 0, 0, 0, 0, 0, ""}, {"engine.temperature", 1000, 0, 0, 0, 0, 0, ""},
                       {"driving.averageConsumption", 1000, 0, 0, 0, 0, 0, ""}, {"engine.consumption", 1000, 0, 0, 0, 0, 0, ""}};
int g_rpm = kNone, g_speed = kNone, g_nm = kNone, g_coolant = kNone, g_oil = kNone;
int g_use10[2] = {kNone, kNone}, g_useUnit = 0;   // the averages times ten; 0: no unit that we know, else the place in kUseEnd + 1

// The number behind "key": in text; kNone if there is none, or if it cannot be true.
int valueOf(const char* text, const char* key, int lowest, int highest) {
    char k[32];
    snprintf(k, sizeof k, "\"%s\"", key);
    const char* p = strstr(text, k);
    if (!p) return kNone;
    p += strlen(k);
    while (*p == ' ' || *p == ':') ++p;
    char* end;
    const long v = strtol(p, &end, 10);
    return end == p || v < lowest || v > highest ? kNone : (int)v;
}

// The same for a number with one digit behind its point, times ten.
int tenthsOf(const char* text, const char* key, int highest) {
    const int whole = valueOf(text, key, 0, highest);
    if (whole == kNone) return kNone;
    char k[32];
    snprintf(k, sizeof k, "\"%s\"", key);
    const char* p = strstr(text, k) + strlen(k);
    while (*p == ' ' || *p == ':') ++p;
    while (*p >= '0' && *p <= '9') ++p;
    const bool part = (*p == '.' || *p == ',') && p[1] >= '0' && p[1] <= '9';      // a comma: if iDrive's language writes it so
    return whole * 10 + (part ? p[1] - '0' : 0);
}

void heard(int f, const bmw::BasicString<unsigned short>& value) {
    char text[160];
    size_t n = 0;
    const unsigned short* p = value.raw();
    while (p && p[n] && n < sizeof text - 1) { text[n] = p[n] < 0x80 ? (char)p[n] : '?'; ++n; }
    text[n] = 0;
    Feed& d = g_feed[f];
    if (d.unanswered) d.answers = 0;                      // it came by itself, after questions in vain: iDrive does not answer
    else if (d.askedMs && !since(d.askedMs, kAnswerMs) && !strcmp(text, d.last)) ++d.answers;
    memcpy(d.last, text, n + 1);
    d.askedMs = 0;
    d.unanswered = 0;
    d.heardMs = nowMs() | 1u;
    if (f == kFeedInjected && d.logged < 60) { ++d.logged; alog("CDS %s = '%s' at %d rpm, %d km/h", d.name, text, g_rpm, g_speed); }
    if (f != kFeedInjected && d.logged < 5) { ++d.logged; alog("CDS %s = '%s'", d.name, text); }
    if (f == kFeedRpm) g_rpm = valueOf(text, "RPMSpeed", 0, 12000);
    if (f == kFeedSpeed) g_speed = valueOf(text, "speedActual", 0, 400);
    if (f == kFeedNm) g_nm = valueOf(text, "torque", -999, 2000);
    if (f == kFeedTemp) {
        g_coolant = valueOf(text, "engine", -50, 200);
        g_oil = valueOf(text, "oil", -50, 250);
    }
    if (f == kFeedUse) {
        const int unit = valueOf(text, "unit", 1, 4);
        g_useUnit = unit == kNone ? 0 : unit == 4 ? 3 : unit == 1 ? 1 : 2;
        g_use10[0] = g_useUnit ? tenthsOf(text, "averageConsumption1", 999) : kNone;
        g_use10[1] = g_useUnit ? tenthsOf(text, "averageConsumption2", 999) : kNone;
    }
}
bool onRpm(void*, const bmw::BasicString<unsigned short>& v) { heard(kFeedRpm, v); return true; }
bool onSpeed(void*, const bmw::BasicString<unsigned short>& v) { heard(kFeedSpeed, v); return true; }
bool onNm(void*, const bmw::BasicString<unsigned short>& v) { heard(kFeedNm, v); return true; }
bool onTemp(void*, const bmw::BasicString<unsigned short>& v) { heard(kFeedTemp, v); return true; }
bool onUse(void*, const bmw::BasicString<unsigned short>& v) { heard(kFeedUse, v); return true; }
bool onInjected(void*, const bmw::BasicString<unsigned short>& v) { heard(kFeedInjected, v); return true; }
bool (*const kOnFeed[kFeeds])(void*, const bmw::BasicString<unsigned short>&) = {&onRpm, &onSpeed, &onNm, &onTemp, &onUse, &onInjected};

void feedsTick() {
    for (int f = 0; f < kFeeds; ++f) {
        Feed& d = g_feed[f];
        bmw::BasicString<char> prop(d.name);
        bmw::CdsDelegate to;
        to.object = g_app;
        to.stub = kOnFeed[f];
        if (!g_watching) g_app->cdsAddPropertyChangedEventHandler(prop, d.intervalMs, to);
        if (d.heardMs && d.answers >= 3 && since(d.heardMs, kGoneMs)) {
            if (f == kFeedRpm) g_rpm = kNone;
            if (f == kFeedSpeed) g_speed = kNone;
            if (f == kFeedNm) g_nm = kNone;
            if (f == kFeedTemp) g_coolant = g_oil = kNone;
            if (f == kFeedUse) g_use10[0] = g_use10[1] = kNone;
        }
        if (d.askedMs && since(d.askedMs, kAnswerMs)) { d.askedMs = 0; ++d.unanswered; }
        const bool quiet = !d.heardMs || since(d.heardMs, kQuietMs);
        if (quiet && !d.askedMs && d.unanswered < 5) {      // the same handler as above: it stays the one for changes too
            d.askedMs = nowMs() | 1u;
            g_app->cdsGetPropertyAsync(prop, to);
        }
    }
    g_watching = true;
}

// ---- the pictures ----
unsigned short g_now[kLastModel - kFirstModel + 1];      // what iDrive shows in each place, 0 not known
int g_left = 0;                                          // how many more this tick may send
int g_sentHere = 0;                                      // pictures sent since the page was opened, for the log

// A place is made visible and enabled before it gets its first picture, as BMW's own plug-in does each time.
// The image's number is that of its model + 1 (make_pages.py, place).
void reveal(int model) {
    enum { kEnabled = 1, kVisible = 3 };
    g_app->setProperty(model + 1, kVisible, bmw::Parcel(true));
    g_app->setProperty(model + 1, kEnabled, bmw::Parcel(true));
}

void show(int model, int picture) {
    unsigned short& now = g_now[model - kFirstModel];
    if (now == picture || g_left <= 0) return;           // what is left over comes with the next tick
    --g_left;
    if (!now) reveal(model);
    now = (unsigned short)picture;
    ++g_sentHere;
    g_app->updateModel(model, bmw::ImageID(picture));
}

// Lit steps of n for value between start and end. In the red at least the first red step (red) is lit; below it the rounding never
// reaches that step, as red is rounded the same way (make_pages.py).
int litSteps(int n, int value, int start, int end, int red, bool inRed) {
    if (value == kNone) return 0;
    int lit = ((value - start) * n * 2 + (end - start)) / (2 * (end - start));   // rounded
    if (value <= start) lit = 0;
    if (lit > n) lit = n;
    if (red >= 0 && inRed && lit <= red) lit = red + 1;
    return lit;
}

void showGauge(const Gauge& g, int scale, int value, int start, int end, bool inRed) {
    const int lit = litSteps(g.blocks * g.per, value, start, end, g.red[scale], inRed);
    for (int b = 0; b < g.blocks; ++b) {
        int here = lit - b * g.per;
        here = here < 0 ? 0 : here > g.per ? g.per : here;
        show(g.at[b], g.pic[scale][b * (g.per + 1) + here]);
    }
}

void showNumber(const Number& c, int value, bool red) {
    int glyph[8], n = 0;
    if (value == kNone) glyph[n++] = kGlyphDash;
    else {
        char s[12];
        snprintf(s, sizeof s, "%d", value);
        for (const char* p = s; *p && n < 8; ++p) glyph[n++] = *p == '-' ? (int)kGlyphMinus : *p - '0';
    }
    const unsigned short* pics = c.glyphs[red ? 1 : 0];
    for (int row = 0; row < 2; ++row) {
        const int cells = row ? c.nEven : c.nOdd;
        const unsigned short* at = row ? c.even : c.odd;
        const bool mine = !c.nEven || (n % 2 == 0) == (row == 1);
        const int first = c.nEven ? (cells - n) / 2 : cells - n;
        for (int i = 0; i < cells; ++i) show(at[i], mine && i >= first && i - first < n ? pics[glyph[i - first]] : kBlank);
    }
}

void showWord(const unsigned short* word, int temperature, int red) {     // the model; nothing, Cold, Hot
    show(word[0], word[temperature == kNone ? 1 : temperature >= red ? 3 : temperature < kColdBelow ? 2 : 1]);
}

void showUse(const unsigned short* face, const Gauge& ring, const Number& whole, const Number& tenth, int v) {
    show(face[0], face[1 + g_useUnit]);
    showGauge(ring, 0, v, 0, g_useUnit ? kUseEnd[g_useUnit - 1] * 10 : 1, false);
    showNumber(whole, v == kNone ? kNone : v / 10, false);
    showNumber(tenth, v == kNone ? kNone : v % 10, false);
}

void drawPage() {
    g_left = kPerTick;
    if (g_page == kUsePage) {
        showUse(kUse1Face, kUse1Ring, kUse1Whole, kUse1Tenth, g_use10[0]);
        showUse(kUse2Face, kUse2Ring, kUse2Whole, kUse2Tenth, g_use10[1]);
        return;
    }
    const int e = g_diesel ? 1 : 0, t = g_nm900 ? 1 : 0;
    const int rpm = g_rpm == kNone ? kNone : (g_rpm + 5) / 10 * 10;      // the last digit would only flicker
    const bool fast = rpm != kNone && rpm >= kRpmRed[e];
    const bool hotWater = g_coolant != kNone && g_coolant >= kCoolantRed, hotOil = g_oil != kNone && g_oil >= kOilRed;
    if (g_page == kDials) {
        show(kRpmFace[0], kRpmFace[1 + e]);
        show(kNmFace[0], kNmFace[1 + t]);
        showNumber(kSpeedNumber, g_speed, false);
        showGauge(kSpeedBar, 0, g_speed, 0, 260, false);
        showNumber(kRpmNumber, rpm, fast);
        showGauge(kRpmRing, e, rpm, 0, kRpmEnd[e], fast);
        showNumber(kNmNumber, g_nm, false);
        showGauge(kNmRing, t, g_nm, 0, kNmEnd[t], false);
        showNumber(kCoolantNumber, g_coolant, hotWater);
        showGauge(kCoolantBar, 0, g_coolant, kCoolantStart, kCoolantEnd, hotWater);
        showWord(kCoolantWord, g_coolant, kCoolantRed);
        showNumber(kOilNumber, g_oil, hotOil);
        showGauge(kOilBar, 0, g_oil, kOilStart, kOilEnd, hotOil);
        showWord(kOilWord, g_oil, kOilRed);
    } else {
        show(kRpmScale[0], kRpmScale[1 + e]);
        showNumber(kRpmTop, rpm, fast);
        showGauge(kRpmStrip, e, rpm, 0, kRpmEnd[e], fast);
        showNumber(kSpeedTile, g_speed, false);
        showGauge(kSpeedMini, 0, g_speed, 0, 260, false);
        showNumber(kTorqueTile, g_nm, false);
        showGauge(kTorqueMini, 0, g_nm, 0, kNmEnd[t], false);
        showNumber(kCoolantTile, g_coolant, hotWater);
        showGauge(kCoolantMini, 0, g_coolant, kCoolantStart, kCoolantEnd, hotWater);
        showWord(kCoolantTileWord, g_coolant, kCoolantRed);
        showNumber(kOilTile, g_oil, hotOil);
        showGauge(kOilMini, 0, g_oil, kOilStart, kOilEnd, hotOil);
        showWord(kOilTileWord, g_oil, kOilRed);
    }
}

void showMenu() {
    g_app->updateModel(kEngineRow, bmw::TextID(g_diesel ? 11 : 10));
    g_app->updateModel(kTorqueRow, bmw::TextID(g_nm900 ? 13 : 12));
}

// ---- the tick: only while one of our pages is shown ----
struct TickRunnable { void** vptr; };
TickRunnable g_tick;
void* g_tickVtbl[5];                  // bmw::Runnable's: [offset to top, typeinfo, ~D1, ~D0, run]
void runNoop(void*) {}

void tick() {
    if (g_want != kNoPage) {
        static const unsigned kFirst[] = {kEvDials, kEvBars, kEvUse};
        const int i = g_want - kDials;
        if (g_used[i] < kEvN * kEvUses) g_app->triggerEvent(kFirst[i] + g_used[i]++ / kEvUses);
        else alog("page %d: its events are used up until iDrive's next start", g_want);
        g_want = kNoPage;
    }
    if (g_shownMs && since(g_shownMs, kProofMs)) {        // iDrive has lived with the pictures
        g_shownMs = 0;
        put("proven");
        drop("showing");
        alog("the pages are proven on this iDrive");
    }
    if (g_page != kNoPage && g_page != kMenu) {
        feedsTick();
        drawPage();
    }
}
void tickRun(void*) {
    g_ticking = false;
    if (!g_app) return;               // destroyed
    tick();
    if (g_page == kNoPage && g_want == kNoPage && !g_shownMs) return;    // started again by the next focus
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
void onFocus(int page, const bmw::Parcel& p) {
    bool on = false;
    p.readBool(on);
    if (!on) {                                                   // the next page may have come before this one went
        alog("page %d closed, %d pictures sent", page, g_page == page ? g_sentHere : 0);
        if (g_page == page) g_page = kNoPage;
        return;
    }
    g_page = page;
    if (page == kMenu) showMenu();
    else {
        memset(g_now, 0, sizeof g_now);                          // everything is sent again
        g_sentHere = 0;
        for (int f = 0; f < kFeeds; ++f) g_feed[f].unanswered = 0;
        if (!g_shownMs && !exists("proven") && put("showing")) g_shownMs = nowMs() | 1u;
    }
    alog("page %d", page);
    startTick();
}
bool onMenuFocus(void*, const bmw::Parcel& p) { onFocus(kMenu, p); return true; }
bool onDialsFocus(void*, const bmw::Parcel& p) { onFocus(kDials, p); return true; }
bool onBarsFocus(void*, const bmw::Parcel& p) { onFocus(kBars, p); return true; }
bool onUseFocus(void*, const bmw::Parcel& p) { onFocus(kUsePage, p); return true; }
bool openDials(void*, const bmw::Parcel&) { g_want = kDials; startTick(); return true; }
bool openBars(void*, const bmw::Parcel&) { g_want = kBars; startTick(); return true; }
bool openUse(void*, const bmw::Parcel&) { g_want = kUsePage; startTick(); return true; }
void choose(bool& what, const char* file) {
    what = !what;
    if (what) put(file); else drop(file);
    alog("%s: %s", file, what ? "yes" : "no");
    showMenu();
}
bool onEngine(void*, const bmw::Parcel&) { choose(g_diesel, "engine.diesel"); return true; }
bool onTorque(void*, const bmw::Parcel&) { choose(g_nm900, "torque.900"); return true; }

bool nothing(void*, const bmw::Parcel&) { return true; }              // a line of text that is a button, so that iDrive scrolls to it

bool appOnInit(void* self) {
    static const struct { unsigned id, kind; bool (*fn)(void*, const bmw::Parcel&); } kHandlers[] = {
        {31, 0, &openDials}, {32, 0, &openBars}, {33, 0, &onEngine}, {34, 0, &onTorque}, {35, 0, &openBars}, {36, 0, &openDials}, {37, 0, &nothing}, {38, 0, &openUse}, {39, 0, &openDials},
        {kMenu, kHandlerFocus, &onMenuFocus}, {kDials, kHandlerFocus, &onDialsFocus}, {kBars, kHandlerFocus, &onBarsFocus}, {kUsePage, kHandlerFocus, &onUseFocus}};
    bmw::PluginApp* app = static_cast<bmw::PluginApp*>(self);
    for (size_t i = 0; i < sizeof kHandlers / sizeof *kHandlers; ++i) {
        bmw::ActionDelegate d;
        d.object = self;
        d.stub = kHandlers[i].fn;
        if (kHandlers[i].kind) app->addHandler(kHandlers[i].id, kHandlers[i].kind, d);
        else app->addHandler(kHandlers[i].id, d);
    }
    const bool ok = reinterpret_cast<OnInitFn>(g_base[2 + kSlotOnInit])(self);
    g_diesel = exists("engine.diesel");
    g_nm900 = exists("torque.900");
    showMenu();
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
    g_page = kNoPage;
    reinterpret_cast<OnFinalizeFn>(g_base[2 + kSlotOnFinalize])(self);
}

bool slotIs(void** vt, int slot, const char* name) {
    void* f = ::sym(name);
    return f && vt[slot] == f;
}

bmw::IPluginApp* createApp(bmw::IDispatcher& dispatcher, const char* name, const bmw::Bundle& params, const bmw::Bundle& config) {
    alog("create(%s) from %s", name ? name : "(null)", dir());
    if (g_app) { alog("already created"); return NULL; }
    if (exists("off")) { alog("off: not created"); return NULL; }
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
    bmw::PluginApp* app = new (mem) bmw::PluginApp(dispatcher, bmw::BasicString<char>(name ? name : "NbtCarInfo4"), params, config);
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
__attribute__((visibility("default"))) NbtPluginAppInfo4 pluginAppInfo = {1, 0, "NbtCarInfo4", "NBT-AAD", &createApp, &destroyApp};
}
