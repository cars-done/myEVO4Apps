// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// In place of QNX Screen and LayerManager, for test_main: one library with both. The layer's order stands in the file "order", all that happens in "events".
// FAKE=nosurface: LayerManager never learns of the window.  FAKE=nowindow: Screen makes none.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <vector>
namespace {
uint32_t mem[2][480 * 1280];
int open_, posts, visible, placed;
unsigned firstPost;
unsigned ms() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000u + t.tv_nsec / 1000000; }
bool fake(const char* what) { const char* e = getenv("FAKE"); return e && !strcmp(e, what); }
void say(const char* s) { FILE* f = fopen("events", "a"); fprintf(f, "%u %s\n", ms(), s); fclose(f); }
void must(bool ok, const char* s) { if (!ok) { say("BAD"); say(s); } }
bool known() { return open_ && posts && !fake("nosurface") && ms() - firstPost > 300; }
}
extern "C" {
int screen_create_context(void** c, int f) { must(f == 0, "context"); *c = mem; return 0; }
int screen_destroy_context(void*) { return 0; }
int screen_create_window_type(void** w, void*, int) { if (fake("nowindow")) return -1; must(!open_, "second window"); open_ = 1; posts = visible = placed = 0; *w = &open_; say("window"); return 0; }
int screen_destroy_window(void*) { must(open_, "destroyed twice"); must(!visible, "destroyed while visible"); open_ = 0; say("destroyed"); return 0; }
int screen_create_window_buffers(void*, int n) { must(n == 2, "buffers"); memset(mem, 0x77, sizeof mem); return 0; }
int screen_set_window_property_iv(void*, int p, const int* v) { if (p == 14) must(*v == 8, "format"); if (p == 40) must(v[0] == 1280 && v[1] == 480, "size"); return 0; }
int screen_set_window_property_cv(void*, int p, int n, const char* v) { must(p == 20 && n == 4 && !strcmp(v, "1291"), "name"); return 0; }
int screen_get_window_property_pv(void*, int p, void** v) { must(p == 37, "buffers"); v[0] = mem[0]; v[1] = mem[1]; return 0; }
int screen_get_buffer_property_pv(void* b, int p, void** v) { must(p == 34, "pointer"); *v = b; return 0; }
int screen_get_buffer_property_iv(void*, int p, int* v) { must(p == 44, "stride"); *v = 5120; return 0; }
int screen_post_window(void*, void* b, int n, const int*, int) {
    must(open_ && n == 1, "post");
    if (!posts++) { firstPost = ms(); for (int i = 0; i < 1280 * 480; ++i) if (((uint32_t*)b)[i]) { must(false, "first picture not empty"); break; } }
    return 0;
}
int ilm_init() { return 0; }
int ilm_commitChanges() { return 0; }
int ilm_surfaceSetVisibility(unsigned s, unsigned v) { must(s == 1291, "surface"); if (!known()) return 1; if (v != (unsigned)visible) say(v ? "visible" : "invisible"); visible = v; return 0; }
int ilm_surfaceSetOpacity(unsigned s, double v) { must(s == 1291 && v == 1.0, "opacity"); return !known(); }
int ilm_surfaceSetSourceRectangle(unsigned s, unsigned x, unsigned y, unsigned w, unsigned h) { must(s == 1291 && !x && !y && w == 1280 && h == 480, "source"); return !known(); }
int ilm_surfaceSetDestinationRectangle(unsigned s, unsigned x, unsigned y, unsigned w, unsigned h) { return ilm_surfaceSetSourceRectangle(s, x, y, w, h); }
int ilm_getSurfaceIDsOnLayer(unsigned layer, int* n, unsigned** ids) {
    must(layer == 0x80000000u, "layer");
    unsigned v[16];
    *n = 0;
    FILE* f = fopen("order", "r");
    while (f && *n < 16 && fscanf(f, "%u", &v[*n]) == 1) ++*n;
    if (f) fclose(f);
    *ids = (unsigned*)malloc(sizeof v);
    memcpy(*ids, v, sizeof v);
    return 0;
}
int ilm_layerSetRenderOrder(unsigned layer, const unsigned* ids, unsigned n) {
    must(layer == 0x80000000u, "layer");
    FILE* f = fopen("order.new", "w");
    char s[200] = "order";
    for (unsigned i = 0; i < n; ++i) { fprintf(f, "%u ", ids[i]); snprintf(s + strlen(s), 12, " %u", ids[i]); }
    fclose(f);
    rename("order.new", "order");
    say(s);
    return 0;
}
}
