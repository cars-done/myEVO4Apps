// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The real program on a pretend screen and car (fake_screen.cpp, fake_net.cpp).   test_main PROGRAM SCENARIO, in an empty folder
#include <signal.h>
#include <stdarg.h>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include "../src/shared.hpp"
using namespace sky;
static int g_checks = 0;
static pid_t g_pid = 0;
static const char* g_name;
#define CHECK(x) do { ++g_checks; if (!(x)) { printf("%s FAILED line %d: %s\n", g_name, __LINE__, #x); if (g_pid) kill(g_pid, SIGKILL); exit(1); } } while (0)
static uint32_t nowMs() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000); }
static Want w;
static uint32_t g_told;
static bool g_talk = true;
static void tell() { w.ms = nowMs(); put(w); g_told = w.ms; }
static std::string all(const char* p) { std::string s; FILE* f = fopen(p, "r"); if (!f) return s; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) s.append(b, n); fclose(f); return s; }
static void write(const char* p, const char* mode, const char* s) { FILE* f = fopen(p, mode); fputs(s, f); fclose(f); }
static void order(const char* s) { write("order.t", "w", s); rename("order.t", "order"); }
static int count(const char* what) { const std::string s = all("events"); int n = 0; for (size_t i = 0; (i = s.find(std::string(" ") + what + "\n", i)) != std::string::npos; ++i) ++n; return n; }
static bool gone() { return g_pid && waitpid(g_pid, NULL, WNOHANG) == g_pid ? (g_pid = 0, true) : !g_pid; }
static bool up() { return count("window") > count("destroyed"); }
static State state() { Status s; return get(s) && fresh(s.ms, nowMs()) ? (State)s.state : kStates; }
static void rest(unsigned ms) {
    for (const uint32_t t = nowMs(); nowMs() - t < ms;) { if (g_talk && nowMs() - g_told > 250) tell(); usleep(5000); }
}
template <typename F> static int until(F f, unsigned ms) {       // how long it took, -1: not in time
    for (const uint32_t t = nowMs(); nowMs() - t < ms;) { if (f()) return (int)(nowMs() - t); if (g_talk && nowMs() - g_told > 250) tell(); usleep(3000); }
    return -1;
}
static bool isUp() { return up() && all("order") == "1291 256 "; }
static bool isDown() { return !up(); }
static void start(const char* program) {
    order("256 ");
    write("events", "w", ""); write("car", "w", "");
    w.on = 1; w.kind = kSnow; w.gear = 3; w.pdc = 0; w.speed = 0;
    tell();
    if (!(g_pid = fork())) { if (!freopen("log", "a", stdout)) _exit(8); execl(program, "nbt-snow-rain", "folder", (char*)NULL); _exit(9); }
}
static void clean() { const std::string s = all("events"); CHECK(s.find("BAD") == std::string::npos); }

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char* program = argv[1];
    const std::string name = g_name = argv[2];
    mkdir("folder", 0755);
    if (name == "normal") {
        start(program);
        CHECK(until(isUp, 6000) >= 2000);                         // not before 2 s
        CHECK(all("folder/trying") == "1\n");
        rest(2500);
        Status s; CHECK(get(s) && s.state == kFalling && s.perSecond >= 20 && s.perSecond <= 27);
        const int second = system((std::string(program) + " folder > second").c_str());
        CHECK(second == 0 && all("second") == "already running\n");
        order("256 "); CHECK(until(isUp, 1000) >= 0);             // iDrive puts its order back
        order("256 1291 "); CHECK(until(isUp, 1000) >= 0);
        order("1282 1291 256 "); int t = until(isDown, 1000); CHECK(t >= 0 && t < 500 && all("order") == "1282 256 "); printf("phone: gone after %d ms\n", t);
        rest(3000); CHECK(!up() && state() == kPhone && all("order") == "1282 256 ");
        order("256 "); CHECK(until(isUp, 5000) >= 1500);
        rest(1000); w.kind = kNothing; tell(); CHECK(until(isDown, 2000) >= 300 && all("order") == "256 "); CHECK(until(isUp, 3000) < 0 && state() == kDry);
        w.kind = kRain; tell(); CHECK(until(isUp, 5000) >= 0);
        w.on = 0; tell(); CHECK(until(gone, 2500) >= 0 && !up() && all("order") == "256 " && all("folder/trying") == "" && access(kStatusFile, F_OK) != 0);
        CHECK(all("sent") == "");                                 // nothing goes to the car but what the client itself says
    } else if (name == "hide") {
        write("folder/frames", "w", "15\n");
        start(program);
        CHECK(until(isUp, 6000) >= 0);
        struct Way { const char *on, *off; int gear, pdc; State s; };
        const Way ways[] = {{"05 00 228 02\n", "05 00 228 03\n", 3, 0, kInReverse}, {NULL, NULL, 2, 0, kInReverse}, {NULL, NULL, 3, 1, kParking}, {NULL, NULL, 4, 1, kParking},
                            {"E2 01 691 01 00 00 00 01 00\n", "E2 01 691 02 00 00 00 02 00\n", 3, 0, kCamera}, {"E2 01 663 02\n", "E2 01 663 01\n", 3, 0, kCamera}};
        for (size_t i = 0; i < sizeof ways / sizeof *ways; ++i) {
            if (ways[i].on) write("car", "a", ways[i].on);
            w.gear = ways[i].gear; w.pdc = ways[i].pdc; tell();
            const int t = until(isDown, 1000);
            CHECK(t >= 0 && t < 400 && all("order") == "256 ");
            printf("way %d: gone after %d ms\n", (int)i, t);
            rest(1200); CHECK(!up() && state() == ways[i].s);
            if (ways[i].off) write("car", "a", ways[i].off);
            w.gear = 3; w.pdc = 0; tell();
            CHECK(until(isUp, 5000) >= 1500);
        }
        Status s; rest(1500); CHECK(get(s) && s.perSecond >= 12 && s.perSecond <= 16);
        kill(g_pid, SIGTERM); CHECK(until(gone, 1000) >= 0 && !up() && all("order") == "256 " && all("folder/trying") == "");
    } else if (name == "driving") {
        start(program); CHECK(until(isUp, 6000) >= 0 && all("folder/trying") == "1\n"); rest(1000);
        write("car", "a", "05 00 228 05\n"); w.gear = 4; w.speed = 30; tell();
        CHECK(until(isDown, 2000) >= 300 && state() == kDriving);
        w.speed = 0; tell(); CHECK(until(isUp, 9000) >= 4500);
        w.speed = kUnknown; tell(); CHECK(until(isDown, 2000) >= 0);
        w.whileDriving = 1; w.speed = 90; tell(); CHECK(until(isUp, 5000) >= 1500);
        write("car", "a", "05 00 228 02\n"); CHECK(until(isDown, 400) >= 0);
        w.on = 0; tell(); CHECK(until(gone, 1000) >= 0);
    } else if (name == "silent") {
        write("folder/trying", "w", "1\n"); write("folder/alpha.plain", "w", "");
        start(program); CHECK(until(isUp, 6000) >= 0 && all("folder/trying") == "2\n");
        g_talk = false; const int t = until(gone, 5000); CHECK(t >= 2500 && !up() && all("order") == "256 " && all("folder/trying") == "2\n");
        tell(); g_talk = true; w.gear = 2;                       // again, and in reverse: that is no try
        start(program); w.gear = 2; tell(); rest(3500); CHECK(!up() && all("folder/trying") == "2\n");
        kill(g_pid, SIGTERM); CHECK(until(gone, 1000) >= 0);
    } else if (name == "minute") {
        start(program); CHECK(until(isUp, 6000) >= 0);
        rest(13000); CHECK(all("folder/trying") == "1\n" && up()); rest(3000); CHECK(all("folder/trying") == "" && up());
        w.on = 0; tell(); CHECK(until(gone, 2500) >= 0);
    } else if (name == "nosurface" || name == "nowindow") {
        setenv("FAKE", argv[2], 1);
        start(program);
        struct F { static bool f() { return state() == kNoWindow; } };
        CHECK(until(F::f, 15000) >= 0); rest(2000); CHECK(!up() && all("order") == "256 " && F::f() && !gone());
        w.on = 0; tell(); CHECK(until(gone, 2500) >= 0);
    } else if (name == "nocar") {
        setenv("FAKE", argv[2], 1);
        start(program); CHECK(until(isUp, 6000) >= 0);            // in P it may fall
        w.gear = 4; tell(); CHECK(until(isDown, 400) >= 0); rest(4000); CHECK(!up() && state() == kNoCar);
        w.on = 0; tell(); CHECK(until(gone, 2500) >= 0);
    } else return 2;
    clean();
    printf("test_main %s: %d checks OK\n", argv[2], g_checks);
}
