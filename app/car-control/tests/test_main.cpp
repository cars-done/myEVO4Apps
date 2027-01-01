// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The finished program as a process of its own, by MOST (fake_most.cpp) or by Ethernet (the gateway is here).   test_main PROGRAM most|ethernet
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include "car.hpp"

static uint32_t ms() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000); }
static Want g_want;
static Status g_status;
static pid_t start(const char* program, const char* mode = NULL) {
    const pid_t p = fork();
    if (!p) {
        const int fd = open("log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        dup2(fd, 1); dup2(fd, 2);
        if (mode) execl(program, program, mode, ".", (char*)NULL);
        else execl(program, program, ".", (char*)NULL);
        _exit(9);
    }
    return p;
}
static void page(int n, bool shown = true) { while (n-- > 0) { if (shown) { g_want.ms = ms(); put(g_want); } usleep(100000); get(g_status); } }
static bool until(int field, int value, int tenths) { while (tenths-- > 0) { page(1); if (g_status.v[field] == value) return true; } return false; }
static bool press(int command, int tenths = 100) { ++g_want.seq; g_want.command = command; g_want.pressMs = ms(); return until(sDone, g_want.seq, tenths); }
static bool ended(pid_t p, int tenths) { while (tenths-- > 0) { int st; if (waitpid(p, &st, WNOHANG) == p) return WIFEXITED(st) && !WEXITSTATUS(st); usleep(100000); } return false; }
static int logged(const char* what) {
    std::string s; char b[4096]; int n, c = 0; const int fd = open("log", O_RDONLY);
    while ((n = read(fd, b, sizeof b)) > 0) s.append(b, n);
    close(fd);
    for (size_t i = s.find(what); i != std::string::npos; i = s.find(what, i + 1)) ++c;
    return c;
}

static volatile int g_cut = 0, g_accepted = 0;
static Car g_car(0x0F1D22);
static void* gateway(void* p) {
    const int l = *(int*)p;
    for (;;) {
        const int fd = accept(l, NULL, NULL);
        ++g_accepted;
        g_car.saved = true;
        Bytes in;
        uint8_t b[600];
        int n;
        while ((n = recv(fd, b, sizeof b, 0)) > 0) {
            in.insert(in.end(), b, b + n);
            while (in.size() >= 8) {
                const size_t len = 6 + (in[0] << 24 | in[1] << 16 | in[2] << 8 | in[3]);
                if (in.size() < len) break;
                CHECK(in[4] == 0 && in[5] == 1 && in[6] == 0xF4);
                const uint8_t unit = in[7];
                const Bytes q(in.begin() + 8, in.begin() + len);
                Bytes out(in.begin(), in.begin() + len);
                in.erase(in.begin(), in.begin() + len);
                out[5] = 2;                             // it confirms every question first
                if (g_cut) { g_cut = 0; shutdown(fd, 2); break; }
                const Reply r = g_car.ask(unit, q, 0);
                if (r.kind != Reply::kSilent) {
                    Bytes a = r.d;
                    if (r.kind == Reply::kRefusal) { a = hex("7F 00 00"); a[1] = q[0]; a[2] = (uint8_t)r.code; }
                    const uint32_t m = a.size() + 2;
                    const uint8_t h[] = {(uint8_t)(m >> 24), (uint8_t)(m >> 16), (uint8_t)(m >> 8), (uint8_t)m, 0, 1, unit, 0xF4};
                    out.insert(out.end(), h, h + 8);
                    out.insert(out.end(), a.begin(), a.end());
                }
                const size_t half = out.size() / 2;       // in two pieces
                send(fd, &out[0], half, MSG_NOSIGNAL); usleep(15000); send(fd, &out[half], out.size() - half, MSG_NOSIGNAL);
            }
        }
        close(fd);
    }
    return NULL;
}

int main(int, char** argv) {
    const bool most = !strcmp(argv[2], "most");
    if (!most) {
        static int l = socket(AF_INET, SOCK_STREAM, 0);
        int one = 1;
        setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
        struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(6801); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(l, (struct sockaddr*)&a, sizeof a) || listen(l, 2)) { perror("gateway"); return 1; }
        pthread_t t; pthread_create(&t, NULL, &gateway, &l);
        FILE* f = fopen("gateway", "w"); fputs("127.0.0.1\n", f); fclose(f);
        setenv("CAR_MOST", "no", 1);
    }
    // for the installer: who is there? It reads that and ends, and leaves nothing behind
    CHECK(ended(start(argv[1], "--who"), 150) && logged(most ? "who: way most" : "who: way ethernet") == 1 && logged("who: engine 0F1D22 known") == 1);
    CHECK(logged("who: gearbox silent") == 1 && logged("who: fits flap yes") == 1 && logged("who: fits filter no") == 1 && logged("who: end") == 1);
    CHECK(!logged("CMD") && !logged("FAILED tests") && access("test.passed", F_OK) != 0 && access("flap.back", F_OK) != 0 && access(kStatusFile, F_OK) != 0);
    g_want.page = kPageTest; g_want.seq = 100; g_want.command = kFlapOpen; g_want.pressMs = ms();      // a press from before
    put(g_want);
    pid_t p = start(argv[1]);
    CHECK(until(sIndex, 0x0F1D22, 120) && g_status.v[sWay] == (most ? kByMost : kByEthernet) && g_status.v[sDone] == 100);
    CHECK(ended(start(argv[1]), 20) && logged("already running") == 1);
    CHECK(ended(start(argv[1], "--who"), 20) && logged("who: way busy") == 1 && logged("who: end") == 2);
    CHECK(press(kTest, 200) && g_status.v[sTest] == kPassed && access("test.passed", F_OK) == 0);
    g_want.page = kPageFlap;
    CHECK(press(kFlapOpen) && until(sFlap, kHeldOpen, 20));
    if (most) {
        CHECK(logged("CMD 12:2F60FD0303E8") == 1 && logged("CMD") == 1);
        page(110, false);                               // the page is gone for 11 s: the program stays, because it holds the flap
        CHECK(!ended(p, 1));
        kill(p, SIGTERM);
        CHECK(ended(p, 30) && logged("CMD 12:2F60FD00") == 1 && access(kStatusFile, F_OK) != 0);
        CHECK(!logged("F190") && !logged("FAILED"));
        p = start(argv[1]);                             // a new one knows that the test was passed
        CHECK(until(sPassed, 1, 60));
        // MHD's own flap command does not lapse: after a crash the next program takes it back
        g_want.tune = kMhd;
        CHECK(press(kFlapClose) && until(sFlap, kHeldClosed, 20) && logged("CMD 12:2F0202") == 1 && access("flap.back", F_OK) == 0);
        kill(p, SIGKILL); waitpid(p, NULL, 0);
        p = start(argv[1]);
        CHECK(until(sPassed, 1, 60)); page(20);
        CHECK(logged("CMD 12:2F0200") == 1 && access("flap.back", F_OK) != 0 && g_status.v[sFlap] == kCarDecides);
        g_want.page = kPageNone; page(1);
        CHECK(!ended(p, 60) && ended(p, 60));           // and ends by itself 10 s after the last page
    } else {
        CHECK(g_car.count("12:2F60FD0303E8") == 1);
        g_cut = 1;                                       // the gateway hangs up: connected again, and the flap still held
        page(150);
        CHECK(g_accepted == 3 && g_status.v[sFlap] == kHeldOpen && g_car.count("12:2F60FD0303E8") >= 2);
        kill(p, SIGTERM);
        CHECK(ended(p, 30) && g_car.commands.back() == "12:2F60FD00");
    }
    printf(g_failed ? "test_main %s: %d of %d FAILED\n" : "test_main %s: all OK (%d failed, %d checks)\n", argv[2], g_failed, g_checks);
    if (g_failed) { kill(p, SIGKILL); if (system("tail -n 40 log")) return 1; }
    return g_failed != 0;
}
