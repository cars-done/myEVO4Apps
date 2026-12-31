// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// A stand-in for BMW's app framework with the iDrive 4 layout, for the tests of both menu entries (this one and ../car-control).
#pragma once
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

namespace bmw {
class IDispatcher {};
class Bundle {};
class Parcel {
public:
    bool value;
    explicit Parcel(bool v = false) : value(v) {}
    void readBool(bool& v) const { v = value; }
};
class Runnable;
class IPluginApp;
template <typename T>
class BasicString {
public:
    BasicString(const T* s) : m_data(strdup(s)) {}
    BasicString(const BasicString& o) : m_data(strdup(o.m_data)) {}
    ~BasicString() { free(m_data); }
    const T* raw() const { return m_data; }
    T* m_data;
};
template <>
class BasicString<unsigned short> {
public:
    explicit BasicString(const char* s) {
        const size_t n = strlen(s);
        m_data = new unsigned short[n + 1];
        for (size_t i = 0; i <= n; ++i) m_data[i] = (unsigned char)s[i];
    }
    ~BasicString() { delete[] m_data; }
    const unsigned short* raw() const { return m_data; }
    unsigned short* m_data;
};
struct TextID { unsigned id; explicit TextID(unsigned i) : id(i) {} };
struct ImageID { unsigned id; explicit ImageID(unsigned i) : id(i) {} };
template <typename R, typename A1, typename A2, typename A3, typename A4>
struct Delegate { void* object; R (*stub)(void*, A1); };
typedef Delegate<bool, const Parcel&, void, void, void> ActionDelegate;
typedef Delegate<bool, const BasicString<unsigned short>&, void, void, void> CdsDelegate;
const size_t kPluginAppStorage = 0x400;
std::map<unsigned, ActionDelegate> g_action, g_focus;
std::map<unsigned, unsigned> g_text, g_image;
std::map<unsigned, bool> g_bool;
std::map<unsigned, int> g_shown;         // component: 1 made visible, 2 enabled, 3 both
std::map<std::string, CdsDelegate> g_cds;
std::map<std::string, int> g_gets;
std::vector<unsigned> g_events;
Runnable* g_posted = 0;
int g_sent = 0, g_deleted = 0, g_baseInit = 0, g_baseFinal = 0;
bool g_shifted = false;
class PluginApp {
public:
    PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&) {}
    virtual ~PluginApp() { ++g_deleted; }
#define V(n) virtual void v##n() {}
    V(2) V(3) V(4) V(5) V(6) V(7) V(8) V(9) V(10) V(11) V(12) V(13) V(14) V(15) V(16) V(17) V(18)
    virtual void onError(unsigned, const BasicString<char>&) {}
    virtual bool onInit() { ++g_baseInit; return true; }
    virtual void onFinalize() { ++g_baseFinal; }
    V(22) V(23) V(24) V(25) V(26) V(27)
    void addHandler(unsigned id, const ActionDelegate& d) { g_action[id] = d; }
    void addHandler(unsigned id, unsigned kind, const ActionDelegate& d) { assert(kind == 1); g_focus[id] = d; }
    void triggerEvent(unsigned id) { g_events.push_back(id); }
    void updateModel(unsigned id, const TextID& t) { g_text[id] = t.id; }
    // iDrive shows a changing picture only in a place that was made visible first (issue 1)
    void updateModel(unsigned id, const ImageID& i) { assert(g_shown[id + 1] == 3); g_image[id] = i.id; ++g_sent; }
    void setProperty(unsigned id, unsigned property, const Parcel& p) { assert(p.value && (property == 1 || property == 3)); g_shown[id] |= property == 3 ? 1 : 2; }
    void updateModel(unsigned id, bool v) { g_bool[id] = v; }
    void post(Runnable* r, unsigned) { assert(!g_posted); g_posted = r; }    // never two ticks at once
    void cdsAddPropertyChangedEventHandler(BasicString<char>& p, unsigned, const CdsDelegate& d) { assert(!g_cds.count(p.m_data)); g_cds[p.m_data] = d; }
    void cdsGetPropertyAsync(BasicString<char>& p, const CdsDelegate& d) { assert(g_cds[p.m_data].stub == d.stub); ++g_gets[p.m_data]; }
    unsigned char pad[0x130];
};
}  // namespace bmw
