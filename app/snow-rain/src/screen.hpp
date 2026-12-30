// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// Our see-through window on the head unit's screen, and its place on top of iDrive in BMW's LayerManager.
//
// The way is that of our volume bar over Android Auto, seen in cars: a window whose name is a number gets the LayerManager surface of that
// number with its first picture; the surface then needs its regions, visibility and a place in the layer's order, first = on top. What was never
// seen in a car: such a window over iDrive alone, and how iDrive 4 mixes half see-through pixels.
#ifndef SNOW_RAIN_SCREEN_HPP
#define SNOW_RAIN_SCREEN_HPP
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sky.hpp"

extern "C" {                    // the few calls of QNX Screen we need
int screen_create_context(void** ctx, int flags);
int screen_destroy_context(void* ctx);
int screen_create_window_type(void** win, void* ctx, int type);
int screen_destroy_window(void* win);
int screen_create_window_buffers(void* win, int count);
int screen_set_window_property_iv(void* win, int prop, const int* val);
int screen_set_window_property_cv(void* win, int prop, int len, const char* val);
int screen_get_window_property_pv(void* win, int prop, void** val);
int screen_get_buffer_property_pv(void* buf, int prop, void** val);
int screen_get_buffer_property_iv(void* buf, int prop, int* val);
int screen_post_window(void* win, void* buf, int count, const int* rects, int flags);
}
#ifndef SNOW_RAIN_ILM
#define SNOW_RAIN_ILM "/opt/sys/lib/libilmClient.gpp.so.1"
#endif

namespace sky {
enum { kSurface = 1291, kIdrive = 256 };       // ours: used by nobody else that we know (1280 to 1282: Android Auto, CarPlay)
const unsigned kLayer = 0x80000000u;

class Window {
public:
    Window() : ctx_(NULL), win_(NULL), next_(0) { buf_[0] = buf_[1] = NULL; at_[0] = at_[1] = NULL; }
    bool isOpen() const { return win_ != NULL; }
    bool open(Canvas& c) {
        enum { kFormat = 14, kName = 20, kPointer = 34, kPosition = 35, kBuffers = 37, kSourceSize = 40, kStride = 44, kUsage = 48 };
        const int format = 8 /* RGBA8888 */, usage = 1 | 4 /* native, write */, size[2] = {kW, kH}, zero[2] = {0, 0};
        char name[12];
        snprintf(name, sizeof name, "%d", kSurface);
        if (!ok(screen_create_context(&ctx_, 0), "context") || !ok(screen_create_window_type(&win_, ctx_, 0), "window") ||
            !ok(screen_set_window_property_cv(win_, kName, (int)strlen(name), name), "name") ||
            !ok(screen_set_window_property_iv(win_, kUsage, &usage), "usage") || !ok(screen_set_window_property_iv(win_, kFormat, &format), "format") ||
            !ok(screen_set_window_property_iv(win_, kSourceSize, size), "size") || !ok(screen_set_window_property_iv(win_, kPosition, zero), "position") ||
            !ok(screen_create_window_buffers(win_, 2), "buffers") || !ok(screen_get_window_property_pv(win_, kBuffers, buf_), "buffers")) { close(); return false; }
        for (int i = 0; i < 2; ++i) {
            int stride = 0;
            if (!buf_[i] || !ok(screen_get_buffer_property_pv(buf_[i], kPointer, &at_[i]), "memory") ||
                !ok(screen_get_buffer_property_iv(buf_[i], kStride, &stride), "stride") || !at_[i] || stride != kW * 4) {
                printf("[Window] buffer %d cannot be used (stride %d)\n", i, stride);
                close();
                return false;
            }
        }
        next_ = 0;
        c.freshBuffers();
        c.begin();                                 // the first picture is empty
        return post(c);
    }
    bool post(Canvas& c) {
        const int all[4] = {0, 0, kW, kH};
        c.copyTo(next_, (uint32_t*)at_[next_]);
        const bool good = ok(screen_post_window(win_, buf_[next_], 1, all, 0), "post");
        next_ ^= 1;
        return good;
    }
    void close() {
        if (win_) screen_destroy_window(win_);
        if (ctx_) screen_destroy_context(ctx_);
        win_ = ctx_ = NULL;
    }

private:
    static bool ok(int r, const char* what) {
        if (r) printf("[Window] %s: %s\n", what, strerror(errno));
        return !r;
    }
    void *ctx_, *win_, *buf_[2], *at_[2];
    int next_;
};

// LayerManager's client library. Signatures as read from the unit's own one (2015); the opacity is a double there.
class Layer {
public:
    Layer() : lib_(NULL), commit_(NULL), visibility_(NULL), opacity_(NULL), source_(NULL), destination_(NULL), setOrder_(NULL), getOrder_(NULL) {}
    bool start() {
        lib_ = dlopen(SNOW_RAIN_ILM, RTLD_NOW | RTLD_LOCAL);
        if (!lib_) { printf("[Layer] %s\n", dlerror()); return false; }
        NoArgs init = (NoArgs)dlsym(lib_, "ilm_init");
        commit_ = (NoArgs)dlsym(lib_, "ilm_commitChanges");
        visibility_ = (SetInt)dlsym(lib_, "ilm_surfaceSetVisibility");
        opacity_ = (SetOpacity)dlsym(lib_, "ilm_surfaceSetOpacity");
        source_ = (SetRect)dlsym(lib_, "ilm_surfaceSetSourceRectangle");
        destination_ = (SetRect)dlsym(lib_, "ilm_surfaceSetDestinationRectangle");
        setOrder_ = (SetOrder)dlsym(lib_, "ilm_layerSetRenderOrder");
        getOrder_ = (GetOrder)dlsym(lib_, "ilm_getSurfaceIDsOnLayer");
        if (!init || !commit_ || !visibility_ || !opacity_ || !source_ || !destination_ || !setOrder_ || !getOrder_) { printf("[Layer] a call is missing\n"); return false; }
        const int r = init();
        if (r) printf("[Layer] ilm_init: %d\n", r);
        return !r;
    }
    enum Look { kFailed, kFree, kTaken };
    // kFree: nothing but iDrive (and us) lies in the layer. mine: we are on top.
    Look look(bool& mine) {
        unsigned ids[kMost];
        const int n = order(ids);
        mine = n > 0 && ids[0] == kSurface;
        if (n < 0) return kFailed;
        for (int i = 0; i < n; ++i) if (ids[i] != kSurface && ids[i] != kIdrive) return kTaken;
        return kFree;
    }
    // False: LayerManager does not know the surface yet, an error, or a phone's picture came in the meantime: its order is left alone.
    bool show() {
        bool mine;
        if (look(mine) != kFree) return false;
        const unsigned ids[2] = {kSurface, kIdrive};
        return !source_(kSurface, 0, 0, kW, kH) && !destination_(kSurface, 0, 0, kW, kH) && !opacity_(kSurface, 1.0) && !visibility_(kSurface, 1) &&
               !commit_() && !setOrder_(kLayer, ids, 2) && !commit_();
    }
    void hide() {                                  // what others have in the layer stays
        visibility_(kSurface, 0);
        commit_();
        unsigned ids[kMost], left[kMost];
        const int n = order(ids);
        int m = 0;
        for (int i = 0; i < n; ++i) if (ids[i] != kSurface) left[m++] = ids[i];
        if (n > 0 && m < n) {
            if (!m) left[m++] = kIdrive;
            setOrder_(kLayer, left, m);
            commit_();
        }
    }

private:
    enum { kMost = 16 };
    typedef int (*NoArgs)();
    typedef int (*SetInt)(unsigned, unsigned);
    typedef int (*SetOpacity)(unsigned, double);
    typedef int (*SetRect)(unsigned, unsigned, unsigned, unsigned, unsigned);
    typedef int (*SetOrder)(unsigned, const unsigned*, unsigned);
    typedef int (*GetOrder)(unsigned, int*, unsigned**);
    int order(unsigned* ids) {
        int n = 0;
        unsigned* p = NULL;
        if (getOrder_(kLayer, &n, &p)) return -1;
        if (!p || n < 0) n = 0;
        if (n > kMost) n = kMost;
        for (int i = 0; i < n; ++i) ids[i] = p[i];
        free(p);
        return n;
    }
    void* lib_;
    NoArgs commit_;
    SetInt visibility_;
    SetOpacity opacity_;
    SetRect source_, destination_;
    SetOrder setOrder_;
    GetOrder getOrder_;
};
}  // namespace sky
#endif
