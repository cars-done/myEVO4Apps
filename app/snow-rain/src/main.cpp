// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// nbt-snow-rain: lets snow or rain fall over iDrive's screen. Started by the menu entry (nbt_snow_rain_app.cpp) while the switch is on.
//   nbt-snow-rain FOLDER       FOLDER: the entry's own one. A file alpha.plain there: the other way to mix half see-through pixels.
//                              frames there (one number, 5 to 30): pictures per second instead of 25.
// It sends nothing to the car. It listens to gear and cameras, and rules.hpp decides. When snow may not be there, there is no window either:
// the cameras get the whole screen. It ends when the switch is off, or when the menu entry has been silent for 3 s.
// Output, by the menu entry: /dev/shmem/nbt-snow-rain.log.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sched.h>
#include <signal.h>
#include <sys/socket.h>
#include <time.h>
#include "car/cameras.hpp"
#include "car/gear.hpp"
#include "most/client.hpp"
#include "rules.hpp"
#include "screen.hpp"
#include "sky.hpp"

#ifndef SNOW_RAIN_PORT
#define SNOW_RAIN_PORT 47218
#endif
#ifndef SNOW_RAIN_TRY_MS
#define SNOW_RAIN_TRY_MS 60000u          // the tests take less
#endif

namespace {
using namespace sky;
volatile sig_atomic_t g_stop = 0;
volatile int g_gear = kUnknown;
void onStop(int) { g_stop = 1; }
void onGear(int gear, void*) { g_gear = gear; }                     // on the MOST client's thread
uint32_t nowMs() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000);
}
void sleepMs(unsigned ms) {
    struct timespec t = {(time_t)(ms / 1000), (long)(ms % 1000) * 1000000L};
    nanosleep(&t, NULL);
}
// Only one of us: a local port, which the system frees even after a crash.
bool alone() {
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(SNOW_RAIN_PORT);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return fd >= 0 && !bind(fd, (struct sockaddr*)&a, sizeof a);
}
bool there(const char* folder, const char* name) {
    char p[256];
    snprintf(p, sizeof p, "%s/%s", folder, name);
    return access(p, F_OK) == 0;
}
int numberIn(const char* folder, const char* name, int lo, int hi, int otherwise) {
    char p[256];
    int n = 0;
    snprintf(p, sizeof p, "%s/%s", folder, name);
    FILE* f = fopen(p, "r");
    if (!f) return otherwise;
    const bool ok = fscanf(f, "%d", &n) == 1 && n >= lo && n <= hi;
    fclose(f);
    return ok ? n : otherwise;
}

// The file trying: how often in a row the head unit went down in the first minute of snow. The menu entry reads it at its next start.
class Trying {
public:
    explicit Trying(const char* folder) : folder_(folder), upMs_(0), up_(false), done_(false) { snprintf(p_, sizeof p_, "%s/trying", folder); }
    void begin(uint32_t ms) {
        if (done_ || up_) return;
        const int n = numberIn(folder_, "trying", 0, 99, 0) + 1;
        FILE* f = fopen(p_, "w");
        if (f) { fprintf(f, "%d\n", n); fclose(f); }
        upMs_ = ms;
        up_ = true;
    }
    void tick(uint32_t ms) { if (up_ && ms - upMs_ > SNOW_RAIN_TRY_MS) { done_ = true; end(); } }
    void end() { if (up_) unlink(p_); up_ = false; }
    void leave() { up_ = false; }                                     // iDrive is gone: that counts

private:
    const char* folder_;
    char p_[256];
    uint32_t upMs_;
    bool up_, done_;
};

class Show {                                                         // window and layer together
public:
    explicit Show(Canvas& c) : c_(c), layer_(false), looked_(0), lookedOnce_(false), taken_(false), up_(false), failed_(0), openedMs_(0) {}
    bool start() { return layer_ = l_.start(); }
    bool up() const { return up_; }
    bool possible() const { return layer_ && failed_ < 3; }
    bool taken() const { return taken_; }
    // Does something else lie on the screen? Four times a second while ours is up, else twice.
    void look(uint32_t ms) {
        if (!layer_ || (lookedOnce_ && ms - looked_ < (up_ ? 250u : 500u))) return;
        looked_ = ms;
        lookedOnce_ = true;
        bool mine = false;
        const Layer::Look k = l_.look(mine);
        if (k == Layer::kFailed) return;
        if ((k == Layer::kTaken) != taken_) { taken_ = k == Layer::kTaken; printf("[Layer] %s\n", taken_ ? "something else lies on the screen" : "only iDrive"); }
        if (up_ && !taken_ && !mine) { printf("[Layer] iDrive has put the order back: ours again\n"); l_.show(); }
    }
    // True when it is on the screen. The surface comes a moment after the first picture: asked again with every turn, for 3 s.
    bool open(uint32_t ms) {
        if (up_) return true;
        if (!possible()) return false;
        if (!w_.isOpen()) {
            if (!w_.open(c_)) { ++failed_; return false; }
            openedMs_ = ms;
        }
        if (l_.show()) { up_ = true; failed_ = 0; printf("[%u] on the screen after %u ms\n", (unsigned)ms, (unsigned)(ms - openedMs_)); return true; }
        if (ms - openedMs_ > 3000) { printf("[Layer] no surface for our window\n"); ++failed_; close(ms); }
        return false;
    }
    bool picture() {
        if (w_.post(c_)) return true;
        ++failed_;
        return false;
    }
    void close(uint32_t ms) {
        if (!w_.isOpen()) return;
        l_.hide();
        w_.close();
        if (up_) printf("[%u] off the screen\n", (unsigned)ms);
        up_ = false;
    }

private:
    Canvas& c_;
    Window w_;
    Layer l_;
    bool layer_;
    uint32_t looked_;
    bool lookedOnce_;
    bool taken_, up_;
    int failed_;
    uint32_t openedMs_;
};
}  // namespace

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc != 2) { printf("usage: nbt-snow-rain FOLDER\n"); return 2; }
    if (!alone()) { printf("already running\n"); return 0; }
    signal(SIGTERM, &onStop);
    signal(SIGINT, &onStop);
    signal(SIGHUP, SIG_IGN);
    signal(SIGPIPE, SIG_IGN);
    static nbt::most::Client most;                                   // its thread uses these to the end
    static nbt::car::CarGear gear;
    static nbt::car::Cameras cameras;
    static Canvas canvas(there(argv[1], "alpha.plain"));
    static Sky sky(nowMs() | 1u);
    const bool listening = gear.attach(most, &onGear, NULL) && cameras.attach(most) && most.start("nbt-snow-rain");
    if (!listening) printf("MOST: not started\n");
    struct sched_param prio;                                         // below iDrive (10): it must not wait for snow. After the MOST thread's start
    int policy;
    if (!pthread_getschedparam(pthread_self(), &policy, &prio)) {
        prio.sched_priority = 8;
        pthread_setschedparam(pthread_self(), policy, &prio);
    }
    const unsigned frameMs = 1000 / numberIn(argv[1], "frames", 5, 30, 25);
    Show show(canvas);
    Trying trying(argv[1]);
    show.start();
    Rules rules;
    Want w;
    Status st;
    int said = -1, pictures = 0, lines = 0;
    unsigned workSum = 0, workMost = 0;
    const uint32_t from = nowMs();
    uint32_t before = from, second = from, minute = from;
    while (!g_stop) {
        alarm(20);                                                   // a call that never comes back ends the program, and with it its window
        const uint32_t t = nowMs();
        const clock_t cpu = clock();
        get(w);
        if (!fresh(w.ms, t) && t - from > (uint32_t)control::kFreshMs) { printf("[%u] the menu entry is silent\n", (unsigned)t); trying.leave(); break; }
        if (w.ms && !w.on && !sky.level()) break;                    // switched off, and faded away
        Car car;
        car.most = listening && most.state() == nbt::most::kUp;
        if (!car.most) g_gear = kUnknown;                            // a change would have been missed
        car.gear = g_gear;
        car.camera = cameras.open() != 0;
        show.look(t);
        car.phone = show.taken();
        State s = rules.now(w, car, t);
        if (!show.possible()) s = kNoWindow;
        const bool soft = s == kDry || s == kDriving || s == kStarting;             // these may fade away; everything else at once
        if (s == kFalling) sky.set(w.kind, w.amount, w.full != 0);
        else if (!soft) sky.hide();
        const float dt = (t - before) / 1000.f;
        before = t;
        if (w.on && s == kFalling) trying.begin(t);
        const bool on = w.on && s == kFalling && show.open(t);
        sky.move(dt, on);
        unsigned work = 0;
        if (show.up() && sky.level() > 0) {
            sky.draw(canvas);
            if (show.picture()) ++pictures;
            work = nowMs() - t;
            workSum += work;
            if (work > workMost) workMost = work;
        } else if (s != kFalling) { show.close(t); trying.end(); }
        trying.tick(t);
        if ((int)s != said && lines < 2000) { ++lines; said = s; printf("[%u] state %d (gear %d / %d, park %d, speed %d, camera %d)\n", (unsigned)t, s, car.gear, w.gear, w.pdc, w.speed, car.camera); }
        if (t - second >= 1000) {
            st.perSecond = (int)(pictures * 1000 / (t - second));
            if (show.up() && t - minute >= 60000 && lines < 2000) { ++lines; minute = t; printf("[%u] %d pictures per second, %u ms each, at most %u\n", (unsigned)t, st.perSecond, pictures ? workSum / pictures : 0, workMost); workMost = 0; }
            second = t;
            pictures = 0;
            workSum = 0;
        }
        st.ms = t;
        st.state = s;
        put(st);
        // never more than a quarter of one processor core, however slow the drawing is
        const unsigned took = nowMs() - t, busy = (unsigned)((clock() - cpu) / (CLOCKS_PER_SEC / 1000));
        const unsigned turn = !show.up() ? 100 : busy * 4 > frameMs ? busy * 4 : frameMs;
        sleepMs(turn > took ? turn - took : 1);
    }
    show.close(nowMs());
    trying.end();
    unlink(kStatusFile);
    printf("ended\n");
    fflush(stdout);
    _exit(0);                                                        // without waiting for the MOST client's thread
}
