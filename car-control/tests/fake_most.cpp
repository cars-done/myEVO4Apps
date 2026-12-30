// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// In place of src/dsi_client.cpp: BMW's MOST server with a gateway behind it that hands questions on to a pretend car. For test_main.
// CAR_MOST=no: the server is never reached. Every command is written to the program's output as "CMD ...".
#include <pthread.h>
#include <unistd.h>
#include <deque>
#include "car.hpp"
#include "dsi_client.hpp"
#include "most/client.hpp"

namespace nbt {
using namespace most;
namespace {
struct Job { uint32_t id; Bytes b; unsigned ms; };
std::deque<Job> g_jobs;
pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
DsiClient* g_client;
DsiClient::AttachedCb g_attached;
DsiClient::DataCb g_data;
void* g_user;
void later(uint32_t id, const Bytes& b, unsigned ms = 0) {
    Job j = {id, b, ms};
    pthread_mutex_lock(&g_lock);
    g_jobs.push_back(j);
    pthread_mutex_unlock(&g_lock);
}
void* server(void*) {
    usleep(300000);
    g_attached(g_client, g_user);
    for (;;) {
        Job j;
        bool have = false;
        pthread_mutex_lock(&g_lock);
        if (!g_jobs.empty()) { j = g_jobs.front(); g_jobs.pop_front(); have = true; }
        pthread_mutex_unlock(&g_lock);
        if (!have) { usleep(2000); continue; }
        usleep(j.ms * 1000);
        g_data(g_client, 0, j.id, 0, &j.b[0], (uint32_t)j.b.size(), g_user);
    }
    return NULL;
}
void answer(uint16_t from, uint8_t unit, const Bytes& in, unsigned ms, bool good = true) {
    Msg m;
    m.txType = 0; m.varTag = 2; m.varVal = 0; m.dst = 0x5000; m.src = from; m.fblock = 6; m.inst = 0xF0; m.fkt = 0x50; m.opType = 0xC; m.hdrTag = 0;
    m.data = hex("F0 63 71 01 0F 0B");
    m.data.push_back(unit); m.data.push_back(0); m.data.push_back((uint8_t)(in.size() + (good ? 0 : 1)));
    m.data.insert(m.data.end(), in.begin(), in.end());
    later(kInfoMessage, buildMessage(m), ms);
}
}  // namespace
DsiClient::DsiClient() : lib_(NULL), conn_(NULL), cli_(NULL), attached_(false), quiet_(false), quietTx_(false), attachedCb_(NULL), dataCb_(NULL), detachedCb_(NULL), user_(NULL) {}
void DsiClient::setCallbacks(AttachedCb a, DataCb d, void* user) { g_attached = a; g_data = d; g_user = user; }
void DsiClient::putU32(std::vector<uint8_t>& v, uint32_t x) { putLe32(v, x); }
void DsiClient::putString(std::vector<uint8_t>& v, const char* s) { v.insert(v.end(), s, s + strlen(s) + 1); }
bool DsiClient::open(const char* name, const char* role, int, int) {
    CHECK(!strcmp(name, "DSYSMOSTServer") && !strcmp(role, "MOSTSubSystem"));
    const char* e = getenv("CAR_MOST");
    if (e && !strcmp(e, "no")) return false;
    g_client = this;
    pthread_t t;
    return !pthread_create(&t, NULL, &server, NULL);
}
bool DsiClient::setNotification(uint32_t attr) {
    // the gateway 0x0123 twice under the same address, and others
    if (attr == kAttrRegistry) later(attr, hex("03 00 00 00 23 01 F0 06 00 02 00 06 23 01 F0 06"));
    if (attr == kAttrCommState) later(attr, hex("02 00 00 00"));
    return true;
}
bool DsiClient::sendRequest(uint32_t id, const std::vector<uint8_t>& p) {
    static Car car(0x0F1D22);
    static int asked = 0;
    if (id == kReqRegisterClient) { later(kInfoClientResponse, hex("07 00 00 00 00 50")); return true; }
    CHECK(id == kReqProcessMessage);
    Msg m;
    CHECK(parseMessage(&p[4], p.size() - 4, m) && m.dst == 0x0123 && m.src == 0x5000 && m.fblock == 6 && m.inst == 0xF0 && m.fkt == 0x50 && m.opType == 0 && m.hdrTag == 0xFFFF && m.varTag == 1);
    CHECK(m.data.size() > 9 && Bytes(m.data.begin(), m.data.begin() + 6) == hex("63 F0 31 01 0F 0B") && (size_t)(m.data[7] << 8 | m.data[8]) == m.data.size() - 9);
    const Bytes q(m.data.begin() + 9, m.data.end());
    const uint8_t unit = m.data[6];
    if (isCommand(q)) printf("CMD %s\n", text(unit, q).c_str());
    car.saved = true;                                   // test.passed is the program's own matter here
    const Reply r = car.ask(unit, q, 0);
    if (r.kind == Reply::kSilent) return true;
    Bytes a = r.d, pending = hex("7F 00 78");
    if (r.kind == Reply::kRefusal) { a = hex("7F 00 00"); a[1] = q[0]; a[2] = (uint8_t)r.code; }
    pending[1] = q[0];
    ++asked;
    answer(0x0200, unit, hex("7F 22 11"), 0);            // from another device
    answer(0x0123, 0x40, hex("7F 22 11"), 0);            // of another unit
    answer(0x0123, unit, a, 0, false);                   // its length is wrong
    if (asked % 4 == 1) answer(0x0123, unit, pending, 5);
    answer(0x0123, unit, a, asked == 9 ? 1500 : 20);     // once later than a question normally waits, after a "pending"
    return true;
}
}  // namespace nbt
