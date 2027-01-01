// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// What the program does, one question at a time and without threads: tests/test_control.cpp runs it against pretend cars.
#ifndef CAR_CONTROL_CONTROL_HPP
#define CAR_CONTROL_CONTROL_HPP
#include "link.hpp"
#include "shared.hpp"

namespace control {
class World {                                // time, files and log
public:
    virtual ~World() {}
    virtual uint32_t now() = 0;
    virtual void sleep(unsigned ms) = 0;
    virtual void publish(const Status& s) = 0;
    virtual void log(const char* line) = 0;
    virtual bool passedLoad(uint32_t& index, int& way) = 0;      // the connection test passed: with which engine unit, which way
    virtual void passedSave(uint32_t index, int way) = 0;
    virtual void passedForget() = 0;                             // a new test begins: what an earlier one said no longer counts
    virtual int flapOwed() = 0;                                  // MHD's flap command that was sent and not taken back yet, also by a program before this one: a FlapState
    virtual void flapOwe(int state) = 0;                         // kCarDecides: nothing any more
};

class Control {
public:
    Control(Link& link, World& world);
    void tick(const Want& w);                // every 100 ms; w.ms tells how old the page's wish is
    void stop();                             // gives the flap back
    bool holding() const { return flap_.want != kCarDecides || (flap_.owed && !flap_.late); }      // the program has to stay
    const Status& status() const { return st_; }

private:
    struct Flap {
        int want, type, tries;
        bool touched, held, high;            // the units may have a command of ours; they have accepted it; given back for the engine speed
        bool letting;                        // high, and the units have not confirmed yet that they let go
        bool owed, late;                     // MHD's own command could not be taken back yet; for so long that the program need not stay for it
        uint32_t sentMs, rpmMs, offMs, waitMs;   // the last command, the last look at the engine, engine off since, "not now" since
        uint32_t letMs, owedMs, owedFrom;    // the last try to let go; the last and the first try to take MHD's back
    };
    Reply ask(uint8_t unit, const Bytes& q, unsigned ms);
    Reply read(uint8_t unit, unsigned id);
    int number(uint8_t unit, unsigned id, size_t bytes, bool isSigned = false);     // kUnknown
    bool index(uint8_t unit, uint32_t& out, Reply* why = NULL);
    int rpm();
    int speed();
    int general(uint8_t pid, unsigned id, unsigned per, int& way);
    bool listed(unsigned id, size_t bytes, unsigned& out);
    struct Listed { unsigned id; int bytes; unsigned raw; Listed(unsigned i, int n) : id(i), bytes(n), raw(0) {} };
    Reply listClear();
    Reply listAdd(unsigned id, int bytes);
    bool listHas(unsigned id) const;
    bool group(int page, const std::vector<Listed>& want);
    void identify();
    void test();
    void press(const Want& w);
    int mayPress();
    int whyOf(const Reply& r);
    bool due(uint32_t& last, unsigned ms);

    Bytes flapQuestion(int want, int type) const;
    int flapSend(int want);
    void flapBack(int why);
    void flapTick();

    int driveState();
    int driveSwitch(bool all);
    int inPark();

    int still(bool cooling);
    int mapSwitch(int map);
    int bm3Read(uint32_t& address);
    int burbles(int setting);
    int cooling(bool on);
    int sound(bool on);
    int flasher(uint8_t what, uint8_t value);
    void tuneTick();

    void filterTick();
    int burnOff();
    void quiet();
    void valuesTick(int page);
    void valuesForget();
    bool valueWanted(int i, int rows, bool gearbox, bool told, bool some) const;
    int valueSize(int i) const;
    void valueTake(int i, bool there, unsigned raw);
    void valuesSum();
    bool gearboxThere();
    bool gearboxTells(unsigned id, unsigned& out);
    bool brief(uint32_t& told, unsigned char& times);

    Link& link_;
    World& world_;
    Status st_;
    Want want_;
    const Engine* engine_;
    bool started_, plainRefused_;            // the first wish has been seen; the diesel wants its values asked for by list
    bool grouped_;                           // for this turn list_ has the values
    int listBusy_;                                        // not now, while a list was made
    int listPage_, noGroup_, listBad_;       // noGroup_: a bit for each page whose values the unit does not take in one list; listBad_: answers of another length
    uint32_t listMs_, retryMs_;              // the list in the unit was made then (0: it is not ours); what was refused was last tried again
    std::vector<Listed> list_;
    std::vector<unsigned> missing_;          // refused
    int lastWay_;
    uint32_t publishMs_;
    int rpmWay_, speedWay_;                  // 0 not known yet, 1 general question, 2 the unit's own value
    uint32_t silentMs_, identifyMs_, driveMs_, tuneMs_, soundMs_, filterMs_, slowMs_;   // silentMs_: the last question without an answer
    Flap flap_;
    uint32_t switch_;                        // BM3: where the map switch of this car's ROM is
    int lastSince_, drops_;                  // regeneration: see filterTick
    bool burning_, blocked_, askedFor_;
    uint32_t hotMs_, doneMs_;
    enum { kValues = 57 };
    uint32_t askedMs_[kValues], valuesMs_, quietMs_;      // the values of these pages: when each was asked for last, the page's last turn, no answer since
    unsigned char later_[kValues];                        // how often in a row the car has said: not now
    int code_, others_;                                   // the last refusal's code, 0: none; others_: a bit for each of kLaterDme that this unit wants
    bool refused_[kValues], brief_;                        // brief_: only what gets no answer goes into the log
    uint32_t toldMs_[kValues + 5];                        // for brief(): each value, and each page's round from the filter's on
    unsigned char toldTimes_[kValues + 5];
    int valuesPage_, boostNow_, boostWant_, outside_, cylinder_[6], learned_[6], excited_, load_, engineOil_, ownOil_;      // the gearbox oil as the engine unit and as the gearbox tells it
    int gearbox_;                                         // 0 not known, 1 one that we know, 2 another one
    uint32_t gearboxMs_;                                  // asked which one it is
    bool six_;                                            // a six-cylinder engine: its fifth or sixth has had a correction
};
}  // namespace control
#endif
