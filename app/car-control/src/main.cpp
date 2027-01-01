// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// nbt-car-control: asks the car's control units for the pages of the entries (nbt_car_control_app.cpp), which starts it.
//   nbt-car-control FOLDER      FOLDER: the entry's own one. test.passed there: the connection test passed, with this engine unit.
//                               gateway there (one line, an address such as 160.48.199.16): ask by Ethernet if it does not go by MOST.
//   nbt-car-control --who FOLDER      for the installer: tells which engine and gearbox are in the car and ends (who.hpp). It only reads.
// It ends 10 s after the last page was left, unless it holds the exhaust flap. When it ends or is killed the car has the flap back: at once,
// or after 20 s by itself. MHD's own flap command does not lapse: the file flap.back tells the next program to take it back.
// Output, by the menu entry: /dev/shmem/nbt-car-control.log. No VIN is ever asked for.
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <deque>
#include "control.hpp"
#include "most/client.hpp"
#include "who.hpp"

#ifdef CAR_CONTROL_HOST_TEST
enum { kOnlyOnePort = CAR_CONTROL_HOST_TEST, kTestNet = 127 };      // several tests at the same time
#else
enum { kOnlyOnePort = 47216, kTestNet = 0 };
#endif

namespace {
using namespace control;
volatile sig_atomic_t g_stop = 0;
void onStop(int) { g_stop = 1; }
uint32_t nowMs() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000);
}
void sleepMs(unsigned ms) {
    struct timespec t = {(time_t)(ms / 1000), (long)(ms % 1000) * 1000000L};
    nanosleep(&t, NULL);
}

class MostWay {
public:
    MostWay() : target_(0) { pthread_mutex_init(&lock_, NULL); }
    bool start() {
        // the one message this client may send: the gateway's own function block, this function, Set
        return client_.allowExact(kMostBlock, kMostInst, kMostFunction, nbt::most::kOpSet, 0x0100, 0xFFFE) &&
               client_.addRoute(kMostBlock, kMostInst, kMostFunction, kMostStatus, &MostWay::onAnswer, this) &&
               client_.addRegistryListener(&MostWay::onRegistry, this) && client_.start("nbt-car-control");
    }
    bool ready() {
        pthread_mutex_lock(&lock_);
        const uint16_t t = target_;
        pthread_mutex_unlock(&lock_);
        return t && client_.state() == nbt::most::kUp;
    }
    Reply ask(uint8_t unit, const Bytes& q, unsigned waitMs) {
        nbt::most::Msg m;
        m.txType = 0;
        m.varTag = 1;
        m.varVal = 0;
        m.src = 0;
        m.fblock = kMostBlock;
        m.inst = kMostInst;
        m.fkt = kMostFunction;
        m.opType = nbt::most::kOpSet;
        m.hdrTag = 0xFFFF;
        m.data = tunnelQuestion(unit, q);
        pthread_mutex_lock(&lock_);
        m.dst = target_;
        in_.clear();
        pthread_mutex_unlock(&lock_);
        if (!m.dst || !client_.send(m)) return Reply(Reply::kNotSent);
        const uint32_t from = nowMs();
        uint32_t until = from + waitMs;
        while ((int32_t)(until - nowMs()) > 0 && nowMs() - from < kLongestMs) {
            Bytes b;
            pthread_mutex_lock(&lock_);
            if (!in_.empty()) { b = in_.front(); in_.pop_front(); }
            pthread_mutex_unlock(&lock_);
            if (b.empty()) { sleepMs(5); continue; }
            const uint8_t* p = NULL;
            size_t n = 0;
            int code;
            if (!tunnelAnswer(unit, &b[0], b.size(), p, n, code)) continue;
            if (code) {
                if (code == 0x78) { until = nowMs() + kPendingMs; continue; }
                printf("the gateway itself refused: %02X\n", code);
                return Reply(Reply::kRefusal, code);
            }
            const int k = match(q, p, n, code);
            if (k == kPending) until = nowMs() + kPendingMs;
            if (k == kNegative) return Reply(Reply::kRefusal, code);
            if (k == kPositive) { Reply r(Reply::kOk); r.d.assign(p, p + n); return r; }
        }
        return Reply(Reply::kSilent);
    }

private:
    static void onAnswer(const nbt::most::View& m, void* user) {            // on the MOST thread: only put aside
        MostWay& w = *static_cast<MostWay*>(user);
        pthread_mutex_lock(&w.lock_);
        if (m.src == w.target_ && m.len && m.len <= 4096 && w.in_.size() < 32) w.in_.push_back(Bytes(m.data, m.data + m.len));
        pthread_mutex_unlock(&w.lock_);
    }
    static void onRegistry(const std::vector<nbt::most::RegistryEntry>& reg, void* user) {
        MostWay& w = *static_cast<MostWay*>(user);
        uint16_t found = 0;
        bool clear = true;
        for (size_t i = 0; i < reg.size(); ++i) {
            if (reg[i].key != nbt::most::registryKey(kMostBlock, kMostInst)) continue;
            if (found && reg[i].address != found) clear = false;
            found = reg[i].address;
        }
        if (!clear || found == 0xFFFF) found = 0;
        printf("gateway by MOST: %04X%s\n", found, clear ? "" : " (more than one: not used)");
        pthread_mutex_lock(&w.lock_);
        w.target_ = found;
        pthread_mutex_unlock(&w.lock_);
    }
    nbt::most::Client client_;
    pthread_mutex_t lock_;
    uint16_t target_;
    std::deque<Bytes> in_;
};

class EthernetWay {
public:
    EthernetWay() : fd_(-1), triedMs_(0) { host_[0] = 0; }
    void use(const char* file) {
        FILE* f = fopen(file, "r");
        if (!f) return;
        if (fscanf(f, "%19s", host_) != 1) host_[0] = 0;
        fclose(f);
        struct in_addr a;
        const unsigned net = inet_aton(host_, &a) ? (unsigned)(ntohl(a.s_addr) >> 24) : 0;
        if (net != 160 && net != 169 && net != 192 && net != 10 && net != kTestNet) {
            printf("gateway: not an address inside the car, not used\n");
            host_[0] = 0;
        }
    }
    bool ready() {
        if (fd_ >= 0) return true;
        if (!host_[0] || (triedMs_ && nowMs() - triedMs_ < 5000)) return false;
        triedMs_ = nowMs() | 1u;
        const int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return false;
        fcntl(fd, F_SETFL, O_NONBLOCK);
        struct sockaddr_in to;
        memset(&to, 0, sizeof to);
        to.sin_family = AF_INET;
        to.sin_port = htons(kEthernetPort);
        inet_aton(host_, &to.sin_addr);
        int failed = 0;
        socklen_t len = sizeof failed;
        if (connect(fd, (struct sockaddr*)&to, sizeof to) && (errno != EINPROGRESS || !wait(fd, true, 1500) ||
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &failed, &len) || failed)) {
            printf("gateway by Ethernet: no connection\n");
            close(fd);
            return false;
        }
        printf("gateway by Ethernet: connected\n");
        fd_ = fd;
        in_.clear();
        return true;
    }
    Reply ask(uint8_t unit, const Bytes& q, unsigned waitMs) {
        if (!ready()) return Reply(Reply::kNotSent);
        const Bytes b = ethernetQuestion(unit, q);
        if (send(fd_, (const char*)&b[0], b.size(), 0) != (ssize_t)b.size()) { drop(); return Reply(Reply::kNotSent); }
        const uint32_t from = nowMs();
        uint32_t until = from + waitMs;
        for (;;) {
            Bytes a;
            const int k = ethernetNext(unit, in_, a);
            if (k == -2) { drop(); return Reply(Reply::kSilent); }
            if (k == 1) {
                int code;
                const int what = match(q, &a[0], a.size(), code);
                if (what == kPending) until = nowMs() + kPendingMs;
                if (what == kNegative) return Reply(Reply::kRefusal, code);
                if (what == kPositive) { Reply r(Reply::kOk); r.d = a; return r; }
            }
            if (k >= 0) continue;
            const int left = (int)(until - nowMs());
            if (left <= 0 || nowMs() - from >= kLongestMs || !wait(fd_, false, left)) return Reply(Reply::kSilent);
            char buf[1024];
            const int n = (int)recv(fd_, buf, sizeof buf, 0);
            if (n <= 0) { drop(); return Reply(Reply::kSilent); }
            in_.insert(in_.end(), (uint8_t*)buf, (uint8_t*)buf + n);
        }
    }

private:
    static bool wait(int fd, bool toWrite, int ms) {
        fd_set s;
        FD_ZERO(&s);
        FD_SET(fd, &s);
        struct timeval t = {ms / 1000, (ms % 1000) * 1000};
        return select(fd + 1, toWrite ? NULL : &s, toWrite ? &s : NULL, NULL, &t) == 1;
    }
    void drop() { close(fd_); fd_ = -1; in_.clear(); printf("gateway by Ethernet: connection ended\n"); }
    char host_[20];
    int fd_;
    uint32_t triedMs_;
    Bytes in_;
};

class CarLink : public Link {
public:
    MostWay most;
    EthernetWay ethernet;
    CarLink() : from_(nowMs()), way_(kConnecting) {}
    int way() {                                // MOST for as long as it is there; Ethernet only if it did not come within 6 s
        if (most.ready()) way_ = kByMost;
        else if (way_ == kByMost || way_ == kConnecting || way_ == kNoWay || way_ == kByEthernet) {
            if (way_ == kByMost) from_ = nowMs();
            way_ = nowMs() - from_ < 6000 ? kConnecting : ethernet.ready() ? kByEthernet : kNoWay;
        }
        return way_;
    }
    Reply ask(uint8_t unit, const Bytes& q, unsigned ms) {
        alarm(60);
        return way_ == kByMost ? most.ask(unit, q, ms) : way_ == kByEthernet ? ethernet.ask(unit, q, ms) : Reply(Reply::kNotSent);
    }

private:
    uint32_t from_;
    int way_;
};

class CarWorld : public World {
public:
    explicit CarWorld(const char* folder) : lines_(0) {
        snprintf(passed_, sizeof passed_, "%s/test.passed", folder);
        snprintf(owed_, sizeof owed_, "%s/flap.back", folder);
    }
    uint32_t now() { return nowMs(); }
    void sleep(unsigned ms) { sleepMs(ms); }
    void publish(const Status& s) { Status t = s; t.ms = nowMs(); put(t); }
    void log(const char* line) {
        if (lines_ < 6000 && ++lines_) printf("[%u] %s\n", (unsigned)nowMs(), line);
    }
    bool passedLoad(uint32_t& index, int& way) {
        FILE* f = fopen(passed_, "r");
        unsigned i = 0, version = 0;
        const bool ok = f && fscanf(f, "%u %x %d", &version, &i, &way) == 3 && version == 1;
        if (f) fclose(f);
        index = i;
        return ok;
    }
    void passedSave(uint32_t index, int way) {
        FILE* f = fopen(passed_, "w");
        if (!f) return;
        fprintf(f, "1 %06X %d\n", (unsigned)index, way);
        fclose(f);
    }
    void passedForget() { unlink(passed_); }
    int flapOwed() {
        FILE* f = fopen(owed_, "r");
        if (!f) return kCarDecides;
        const int c = fgetc(f);
        fclose(f);
        return c == '0' + kHeldOpen ? kHeldOpen : kHeldClosed;      // the file alone says that there is something to take back
    }
    void flapOwe(int state) {
        if (state == kCarDecides) { unlink(owed_); return; }
        FILE* f = fopen(owed_, "w");
        if (!f) return;
        fprintf(f, "%d\n", state);
        fclose(f);
    }

private:
    char passed_[256], owed_[256];
    int lines_;
};

// Only one of us: a local port, which the system frees even after a crash.
bool alone() {
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(kOnlyOnePort);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return fd >= 0 && !bind(fd, (struct sockaddr*)&a, sizeof a);
}

// Over SSH the other processor's search path for libraries comes along: start once more with the one that iDrive has on this one.
void rightLibraries(char** argv) {
    if (getenv("NBT_CAR_WHO")) return;
    setenv("NBT_CAR_WHO", "1", 1);
    setenv("LD_LIBRARY_PATH", "/boot/lib:/lib:/usr/lib:/opt/sys/lib:/opt/mm/lib:/opt/os/lib:/opt/car/lib", 1);
    execv(argv[0], argv);
}
int tellWho(const char* folder) {
    if (!alone()) { printf("who: way busy\nwho: end\n"); return 0; }
    alarm(40);
    static CarLink link;
    char gateway[256];
    snprintf(gateway, sizeof gateway, "%s/gateway", folder);
    link.ethernet.use(gateway);
    if (!link.most.start()) printf("MOST: not started\n");
    while (link.way() == kConnecting) sleepMs(50);          // 6 s at most
    printf("%s", who(link).c_str());
    fflush(stdout);
    _exit(0);
}
}  // namespace

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc == 3 && !strcmp(argv[1], "--who")) { rightLibraries(argv); return tellWho(argv[2]); }
    if (argc != 2) { printf("usage: nbt-car-control [--who] FOLDER\n"); return 2; }
    if (!alone()) { printf("already running\n"); return 0; }
    signal(SIGTERM, &onStop);
    signal(SIGINT, &onStop);
    signal(SIGHUP, SIG_IGN);
    signal(SIGPIPE, SIG_IGN);
    static CarLink link;                       // the MOST client's thread uses it to the end
    CarWorld world(argv[1]);
    char gateway[256];
    snprintf(gateway, sizeof gateway, "%s/gateway", argv[1]);
    link.ethernet.use(gateway);
    if (!link.most.start()) printf("MOST: not started\n");
    Control c(link, world);
    uint32_t seenMs = nowMs();
    Want w;
    while (!g_stop) {
        alarm(60);                             // a send that never comes back ends the program: the flap is then free after 20 s, MHD's with the next one
        get(w);
        if (w.page != kPageNone && fresh(w.ms, nowMs())) seenMs = nowMs();
        if (!c.holding() && nowMs() - seenMs > 10000) break;
        const uint32_t from = nowMs();
        c.tick(w);
        world.publish(c.status());
        sleepMs(nowMs() - from > 30 ? 20 : 100);      // a page that is asking goes on at once
    }
    c.stop();
    unlink(kStatusFile);
    printf("ended\n");
    fflush(stdout);
    _exit(0);                                  // without waiting for the MOST client's thread
}
