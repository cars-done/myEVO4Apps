// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// In place of src/dsi_client.cpp, for test_main: BMW's MOST server. Lines added to the file "car" are messages of the car: fblock inst fkt data (hex).
// FAKE=nocar: the server is never reached. Whatever the program would send to the car is an error.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "dsi_client.hpp"
#include "most/client.hpp"
namespace nbt {
using namespace most;
namespace {
DsiClient* g_client;
DsiClient::AttachedCb g_attached;
DsiClient::DataCb g_data;
void* g_user;
volatile bool g_registered;
typedef std::vector<uint8_t> B;
B hex(const char* s) { B b; unsigned v; int n; while (sscanf(s, " %2x%n", &v, &n) == 1) { b.push_back((uint8_t)v); s += n; } return b; }
void give(uint32_t id, const B& b) { g_data(g_client, 0, id, 0, &b[0], (uint32_t)b.size(), g_user); }
void* server(void*) {
    usleep(300000);
    g_attached(g_client, g_user);
    usleep(100000);
    give(kAttrRegistry, hex("02 00 00 00 23 01 F0 06 00 02 00 06"));
    give(kAttrCommState, hex("02 00 00 00"));
    give(kInfoClientResponse, hex("07 00 00 00 00 50"));
    for (long at = 0;; usleep(10000)) {
        FILE* f = fopen("car", "r");
        if (!f) continue;
        fseek(f, at, SEEK_SET);
        char line[200];
        while (fgets(line, sizeof line, f) && strchr(line, '\n')) {
            at = ftell(f);
            unsigned fb, inst, fkt;
            int n = 0;
            if (sscanf(line, "%x %x %x%n", &fb, &inst, &fkt, &n) != 3) continue;
            Msg m;
            m.txType = 0; m.varTag = 2; m.varVal = 0; m.dst = 0x5000; m.src = 0x0200; m.fblock = fb; m.inst = inst; m.fkt = fkt; m.opType = 0xC; m.hdrTag = 0;
            m.data = hex(line + n);
            give(kInfoMessage, buildMessage(m));
        }
        fclose(f);
    }
    return NULL;
}
}  // namespace
DsiClient::DsiClient() : lib_(NULL), conn_(NULL), cli_(NULL), attached_(false), quiet_(false), quietTx_(false), attachedCb_(NULL), dataCb_(NULL), detachedCb_(NULL), user_(NULL) {}
void DsiClient::setCallbacks(AttachedCb a, DataCb d, void* user) { g_attached = a; g_data = d; g_user = user; }
void DsiClient::putU32(std::vector<uint8_t>& v, uint32_t x) { putLe32(v, x); }
void DsiClient::putString(std::vector<uint8_t>& v, const char* s) { v.insert(v.end(), s, s + strlen(s) + 1); }
bool DsiClient::open(const char*, const char*, int, int) {
    const char* e = getenv("FAKE");
    if (e && !strcmp(e, "nocar")) return false;
    g_client = this;
    pthread_t t;
    return !pthread_create(&t, NULL, &server, NULL);
}
bool DsiClient::setNotification(uint32_t) { return true; }
bool DsiClient::sendRequest(uint32_t id, const std::vector<uint8_t>& p) {
    if (id == kReqProcessMessage) {
        Msg m;
        parseMessage(&p[4], p.size() - 4, m);
        FILE* f = fopen("sent", "a");
        fprintf(f, "%02X %02X %03X op %X:", m.fblock, m.inst, m.fkt, m.opType);
        for (size_t i = 0; i < m.data.size(); ++i) fprintf(f, " %02X", m.data[i]);
        fprintf(f, "\n");
        fclose(f);
    }
    return true;
}
}  // namespace nbt
