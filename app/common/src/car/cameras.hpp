// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 CarsDone
// Side view cameras and night vision: the phone's picture steps aside while iDrive shows one of them, as in reverse. Only
// listened to: MOST FBlock 0xE2, Status messages of the camera's control unit to iDrive.
//   fkt 691 side view      byte 0 display request 1 on, 2 off, 3 invalid; byte 4 video output 1 on, 2 off (6 bytes at least)
//   fkt 663 night vision   byte 0: 2 picture on, 1 off, 3 invalid
// Functions, values and when iDrive opens and closes the view: looked up in iDrive 4's own program (2026-12-28). Not yet seen in
// a car, so every change is logged. The reversing camera is the gear's (car/gear.hpp).
#ifndef CAR_CAMERAS_HPP
#define CAR_CAMERAS_HPP
#include "most/client.hpp"
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>

namespace nbt {
namespace car {

const uint8_t kCameraFBlock = 0xE2;
const uint16_t kSideViewFkt = 0x691, kNightVisionFkt = 0x663;

class Cameras {
public:
    enum { kSide = 1, kNight = 2, kMaxLogs = 60 };
    Cameras() : wake_(NULL), open_(0), logs_(0) { pthread_mutex_init(&m_, NULL); last_[0] = last_[1] = -1; }

    // Before the client's start(). False: no room for the routes, or for the link's state.
    bool attach(most::Client& c, volatile sig_atomic_t* wake = NULL) {
        wake_ = wake;
        return c.addRoute(kCameraFBlock, most::kAny, kSideViewFkt, most::kOpStatus, &onSide, this) &&
               c.addRoute(kCameraFBlock, most::kAny, kNightVisionFkt, most::kOpStatus, &onNight, this) &&
               c.addLinkListener(&onLink, this);
    }
    // kSide | kNight: iDrive shows it now
    int open() const { pthread_mutex_lock(&m_); const int o = open_; pthread_mutex_unlock(&m_); return o; }

private:
    void set(int which, bool on) {                  // under m_
        const int now = on ? open_ | which : open_ & ~which;
        if (now == open_) return;
        open_ = now;
        printf("[Camera] %s %s\n", which == kSide ? "side view" : "night vision", on ? "opened" : "closed");
        if (wake_) *wake_ = 1;
    }
    void log(int i, const most::View& m, int v) {   // under m_: the first ones of a car tell whether the above is right
        if (v == last_[i] || logs_ >= kMaxLogs) return;
        last_[i] = v;
        ++logs_;
        printf("[Camera] E2/%02X fkt %03X, %u bytes:", m.inst, m.fkt, (unsigned)m.len);
        for (size_t k = 0; k < m.len && k < 8; ++k) printf(" %02x", m.data[k]);
        printf("\n");
    }
    static void onSide(const most::View& m, void* self) {
        Cameras* c = static_cast<Cameras*>(self);
        if (m.len < 5) return;
        pthread_mutex_lock(&c->m_);
        c->log(0, m, m.data[0] << 8 | m.data[4]);
        if (m.data[0] == 1) c->set(kSide, true);
        else if (m.data[0] == 2 && m.data[4] == 2) c->set(kSide, false);
        pthread_mutex_unlock(&c->m_);
    }
    static void onNight(const most::View& m, void* self) {
        Cameras* c = static_cast<Cameras*>(self);
        if (m.len < 1) return;
        pthread_mutex_lock(&c->m_);
        c->log(1, m, m.data[0]);
        if (m.data[0] == 2) c->set(kNight, true);
        else if (m.data[0] == 1) c->set(kNight, false);
        pthread_mutex_unlock(&c->m_);
    }
    static void onLink(most::LinkState s, void* self) {   // the "off" could be missed: not hidden for good
        Cameras* c = static_cast<Cameras*>(self);
        if (s == most::kUp) return;
        pthread_mutex_lock(&c->m_);
        c->set(kSide, false);
        c->set(kNight, false);
        pthread_mutex_unlock(&c->m_);
    }

    volatile sig_atomic_t* wake_;
    mutable pthread_mutex_t m_;
    int open_, logs_, last_[2];
};

} // namespace car
} // namespace nbt
#endif
