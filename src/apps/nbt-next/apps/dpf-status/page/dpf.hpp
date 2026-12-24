// SPDX-License-Identifier: GPL-3.0-only
// cardiag DPF page (2026-12-18): the screen and how it picks its images from nbt_dpf's record
// (Based on myNBT-iD4-Apps by Kamil Bugla (Kammelleon), https://github.com/Kammelleon)
#ifndef APPS_DPF_STATUS_PAGE_DPF_HPP
#define APPS_DPF_STATUS_PAGE_DPF_HPP
#include "apps/cardiag/link.hpp"
#include "apps/cardiag/ram_files.h"
#include "platform/sport-page/images.hpp"
#include "platform/sport-page/sport-page.hpp"
#include <stdlib.h>

namespace dpf {
// soot and ash in 0.1 g, km since the last regeneration, average interval km, exhaust before the filter °C, filter
// pressure difference in 0.1 hPa, regeneration (0 not needed, 1 asked, 2 running, 9 other), coolant °C, rpm (no longer
// asked), fuel since the last regeneration 0.1 l, calculated soot 0.1 g, lock (engine's raw number, 0 = none),
// interrupted (raw), engine minutes since the last regeneration; history: odometer km at the last 5 regenerations
enum { soot, ash, km, interval, exhaust, diff, regen, coolant, rpm, fuel, soot_calc, lock, interrupted, minutes, active, fields };
enum { history = 5 };
struct Values {
    bool have;
    int state;
    bool valid[fields];
    long value[fields];
    bool hist_valid;
    long hist[history];
    unsigned asked;             // the regeneration request: number of the press, phase and reason (reader/cardiag.c RQ_*, NO_*)
    int phase, reason;
    Values() : have(false), state(0), hist_valid(false), asked(0), phase(0), reason(0) {
        for (int i = 0; i < fields; ++i) { valid[i] = false; value[i] = 0; }
        for (int i = 0; i < history; ++i) hist[i] = 0;
    }
    bool locked() const { return valid[lock] && value[lock] != 0; }
};
// "P1 <seq> <state> <fifteen fields, x = unknown>\nH <five odometers>\nR <number> <phase> <reason> <minutes>" (reader/cardiag.c)
inline Values parse(const char* text) {
    Values v;
    if (strncmp(text, "P1 ", 3)) return v;
    const char* p = text + 3;
    char* end;
    strtoul(p, &end, 10);
    if (end == p) return v;
    p = end;
    v.state = (int)strtol(p, &end, 10);
    if (end == p) return v;
    p = end;
    for (int i = 0; i < fields; ++i) {
        while (*p == ' ') ++p;
        if (*p == 'x') { ++p; continue; }
        const long x = strtol(p, &end, 10);
        if (end == p) return v;
        v.valid[i] = true;
        v.value[i] = x;
        p = end;
    }
    v.have = true;
    const char* h = strstr(p, "\nH ");
    if (h) {
        p = h + 3;
        bool all = true;
        for (int i = 0; i < history && all; ++i) {
            while (*p == ' ') ++p;
            const long x = strtol(p, &end, 10);
            if (end == p) all = false; else { v.hist[i] = x; p = end; }
        }
        v.hist_valid = all;
    }
    const char* r = strstr(text, "\nR ");
    if (r) sscanf(r + 3, "%u %d %d", &v.asked, &v.phase, &v.reason);
    return v;
}

// REGEN caption offset (panel/layout.py), the user's three words (12-24): 3 ACTIVE while the engine says so (467E bit 1),
// else by the soot: 2 NEEDED from 20 g, 1 NOT NEEDED below; 0 (empty) without a reading. The engine's own demand (44BB) is
// not shown: it only decides whether a request may go out (reader/cardiag.c)
enum { soot_needed = 200 };   // 0.1 g
inline unsigned regen_caption(const Values& v) {
    if (v.valid[active] && v.value[active]) return 3;
    if (!v.valid[soot]) return 0;
    return v.value[soot] >= soot_needed ? 2 : 1;
}
// the answer to a press, its place in MESSAGES (panel/layout.py), 0 none; how it goes on is the REGEN caption's to say
inline unsigned request_message(const Values& v) {
    static const unsigned char by_phase[10] = {0, 8, 9, 10, 13, 14, 0, 0, 0, 0};
    if (v.phase == 6) return v.reason >= 1 && v.reason <= 9 ? 14 + unsigned(v.reason) : 23;
    return v.phase > 0 && v.phase < 10 ? by_phase[v.phase] : 0;
}

struct Models : sport_page::ImageSet<32, 63> {
    enum { size = 63 - start + 1 };
    void decimal(unsigned model, unsigned base, unsigned cells, long value, bool valid) {
        number(model, base, cells, int(value / 10), valid);
        if (valid && value < 0 && value > -10) at(model+1) = base+10;
        at(model+cells) = base+12 + (valid ? unsigned(value < 0 ? -value : value) % 10 : 10);
    }
    Models(const Values& v, unsigned message) {
        const bool* ok = v.valid;
        const long* x = v.value;
        decimal(32, 57001, 3, x[soot], ok[soot]);
        at(36) = 57070 + level(ok[soot] ? int(x[soot]) : 0, 300, 40);
        at(37) = 57152 + regen_caption(v);
        number(38, 57001, 3, int(x[exhaust]), ok[exhaust]);
        at(41) = 57111 + level(ok[exhaust] ? int(x[exhaust]) : 0, 800, 40);
        number(42, 57024, 4, int(x[km]), ok[km]);
        number(46, 57024, 4, int(x[interval]), ok[interval]);
        decimal(50, 57024, 2, x[ash], ok[ash]);
        number(53, 57047, 3, int(x[diff] / 10), ok[diff]);
        number(56, 57047, 3, int(x[coolant]), ok[coolant]);
        decimal(59, 57047, 3, x[fuel], ok[fuel]);   // fuel since the last regeneration, l (the engine asks at its own limit)
        at(63) = 57160 + message;
    }
};
}

namespace sport_page {
class Dpf : public Screen {
public:
    enum { open_action = 203, yes_action = 211, no_action = 212, window_event = 206 };   // page/template.xml
    Dpf() : link_(RAM3_DPF_WANT, RAM3_DPF_RECORD, RAM3_DPF_ALIVE, DPF_PROGRAM), asked_(0), opened_(0), fresh_(false), pending_(false), answered_(false), running_(false) {}
    unsigned first() const { return dpf::Models::start; }
    unsigned count() const { return dpf::Models::size; }
    unsigned readings() const { return 0; }
    const char* program() const { return running_ ? 0 : DPF_PROGRAM; }   // not a second one after the window
    // the values of the last visit stay (user 12-24) until the engine gives new ones, about a second later
    void enter() {
        const uint64_t now = page_runtime::now_ms();
        running_ = link_.resumed(now);
        link_.enter(now);
        fresh_ = false;
    }
    // the Regeneration window keeps the connection, any other way out of the page ends it (user 12-24)
    void left() {
        const uint64_t now = page_runtime::now_ms();
        if (opened_ && now - opened_ < 3000) { link_.hold(now); note("connection kept for the window"); }
        opened_ = 0;
    }
    unsigned option(unsigned i) const {
        static const unsigned ids[3] = {open_action, yes_action, no_action};
        return i < 3 ? ids[i] : 0;
    }
    unsigned window(unsigned action, bool& shown) const {
        shown = action == open_action;
        return window_event;
    }
    // the window may be in front of the page or hide it: "yes" is only noted here, select() asks once the page is shown
    void press(unsigned action) {
        const uint64_t now = page_runtime::now_ms();
        if (action == open_action) opened_ = now;
        if (action != yes_action || (asked_ && now - asked_ < 8000)) return;
        asked_ = now;
        pending_ = true;
        answered_ = false;
        note("regeneration: yes");
    }
    void select(const SportData&, unsigned* ids) {
        const uint64_t now = page_runtime::now_ms();
        if (pending_) {
            pending_ = false;
            if (now - asked_ < 10000) {
                link_.ask("regen", now);
                note("regeneration asked");
            } else asked_ = 0;
        }
        if (link_.tick(now)) take(dpf::parse(link_.text()));
        // 0 none, 1 connecting, 2 no MOST link, 3 no tunnel, 4 engine silent, 5 not a known diesel, 6 reader stopped
        unsigned message = fresh_ ? 0 : values_.state >= 2 && values_.state <= 5 ? unsigned(values_.state) : 1;
        if (link_.stopped(now)) {
            message = 6;
            forget_state();
        }
        if (asked_ && values_.asked == link_.number()) answered_ = true;   // stays so when the program starts anew
        const bool mine = answered_;
        if (asked_ && (mine || now - asked_ > 15000)) link_.settle();   // taken, or too late for it
        if (asked_ && !mine && now - asked_ < 15000) message = message > 1 ? message : 8;
        else if (asked_ && !mine && now - asked_ < 30000) message = message > 1 ? message : 7;
        else if (!message) message = dpf::request_message(values_);
        copy(dpf::Models(values_, message), ids);
    }
    void blank(unsigned* ids) { copy(dpf::Models(values_, 0), ids); }

private:
    void take(const dpf::Values& v) {
        if (v.have && v.state == 1) {
            values_ = v;
            fresh_ = true;
            return;
        }
        fresh_ = false;
        values_.state = v.have ? v.state : 0;
        if (!v.have) return;
        values_.asked = v.asked;
        values_.phase = v.phase;
        values_.reason = v.reason;
        if (v.state >= 2) forget_state();
    }
    // numbers may stay when the engine does not answer; "ACTIVE" may not, it is about now
    void forget_state() { values_.valid[dpf::regen] = values_.valid[dpf::active] = false; }

    cardiag::Link link_;
    dpf::Values values_;
    uint64_t asked_, opened_;
    bool fresh_, pending_, answered_, running_;
};
}
#endif
