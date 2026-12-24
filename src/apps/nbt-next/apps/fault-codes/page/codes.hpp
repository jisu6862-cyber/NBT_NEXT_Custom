// SPDX-License-Identifier: GPL-3.0-only
// cardiag Fault codes page (2026-12-18): the screen, its two toolbar buttons and how it picks its images from
// nbt_codes' record. (Based on myNBT-iD4-Apps by Kamil Bugla (Kammelleon), https://github.com/Kammelleon)
#ifndef APPS_FAULT_CODES_PAGE_CODES_HPP
#define APPS_FAULT_CODES_PAGE_CODES_HPP
#include "apps/cardiag/link.hpp"
#include "apps/cardiag/ram_files.h"
#include "platform/sport-page/images.hpp"
#include "platform/sport-page/sport-page.hpp"
#include <stdlib.h>

namespace codes {
// the units in nbt_codes' order (reader/cardiag.c); their names are images 58300 + index (panel/layout.py)
const unsigned char units[] = {0x12, 0x18, 0x19, 0x1C, 0x29, 0x2A, 0x30, 0x38, 0x39, 0x01, 0x40, 0x72, 0x78, 0x60, 0x63,
                               0x10, 0x56, 0x5D, 0x67, 0x6B, 0x6D, 0x6E, 0x71, 0x36, 0x37, 0x0D, 0x16, 0x17, 0x20, 0x21,
                               0x22, 0x2B, 0x2C, 0x35, 0x3D, 0x41, 0x44, 0x50, 0x54, 0x57, 0x61, 0x64, 0x68, 0x73};
enum { unit_count = sizeof units, rows = 7, max_codes = 64 };

struct Code { unsigned unit, code, status; };
// "C1 <seq> <phase> <x> <y> <z>" then "<unit> <code> <status>" per line, all hex
struct Record {
    bool have;
    int phase, x, y, z;
    unsigned count;
    Code code[max_codes];
    Record() : have(false), phase(0), x(0), y(0), z(0), count(0) {}
};
inline Record parse(const char* text) {
    Record r;
    unsigned seq;
    if (sscanf(text, "C1 %u %d %d %d %d", &seq, &r.phase, &r.x, &r.y, &r.z) != 5) return r;
    r.have = true;
    const char* p = strchr(text, '\n');
    while (p && *++p && r.count < max_codes) {
        Code c;
        if (sscanf(p, "%x %x %x", &c.unit, &c.code, &c.status) == 3) r.code[r.count++] = c;
        p = strchr(p, '\n');
    }
    return r;
}

struct Models : sport_page::ImageSet<32, 73> {
    enum { size = 73 - start + 1 };
    Models(const Record& r, unsigned message, bool codes_known) {
        const bool listed = codes_known && (r.phase == 2 || r.phase == 6 || r.phase == 8);
        for (unsigned k = 0; k < rows; ++k) {
            const unsigned m = 32 + 5 * k;
            if (!listed || k >= r.count) {
                at(m) = 58344;
                at(m+1) = at(m+2) = at(m+3) = 58256;   // the blank after 00 .. FF
                at(m+4) = 58350;
                continue;
            }
            const Code& c = r.code[k];
            unsigned name = 58344;
            for (unsigned i = 0; i < unit_count; ++i) if (units[i] == c.unit) name = 58300 + i;
            at(m) = name;
            at(m+1) = 58000 + ((c.code >> 16) & 0xFF);
            at(m+2) = 58000 + ((c.code >> 8) & 0xFF);
            at(m+3) = 58000 + (c.code & 0xFF);
            at(m+4) = 58350 + ((c.status & 1) ? 1 : (c.status & 8) ? 2 : (c.status & 4) ? 3 : 0);
        }
        const unsigned more = listed && r.count > rows ? r.count - rows : 0;
        at(67) = 58360 + (more > 20 ? 20 : more);
        at(68) = 58400 + message;
        number(69, 58500, 2, int(r.count), listed);
        number(71, 58500, 2, r.x, codes_known && r.phase == 2);
        const bool busy = r.phase == 1 || r.phase == 7;
        at(73) = 58600 + (busy && r.y > 0 ? level(r.x, unsigned(r.y), 20) : r.phase == 2 || r.phase == 8 ? 20 : 0);
    }
};
}

namespace sport_page {
class Codes : public Screen {
public:
    Codes() : link_(RAM3_CODES_WANT, RAM3_CODES_RECORD, RAM3_CODES_ALIVE, CODES_PROGRAM), asked_(0) { lines_[0] = lines_[1] = lines_[2] = 0; }
    unsigned first() const { return codes::Models::start; }
    unsigned count() const { return codes::Models::size; }
    unsigned readings() const { return 0; }
    const char* program() const { return CODES_PROGRAM; }
    bool buttons() const { return true; }
    // the clear page (template.xml): open_action opens it from the toolbar and fills its lines; clear_action is its
    // "Clear codes now", which starts the clear right there (no jump back: that would put the clear page behind this
    // one, so BACK would lead to it again, emulator 12-18). BACK then shows this page with the result.
    enum { open_action = 209, clear_action = 211, first_line = 214, line_count = 3 };
    unsigned option(unsigned i) const { return i == 0 ? open_action : i == 1 ? clear_action : 0; }
    void enter() {
        link_.enter(page_runtime::now_ms());
        record_ = codes::Record();
    }
    // 21: the toolbar's read again
    void press(unsigned action) {
        const uint64_t now = page_runtime::now_ms();
        if (action == 21) { link_.ask("read", now); note("read again"); }
        if (action == open_action) {
            lines_[0] = "All stored fault codes of every unit will be cleared.";
            lines_[1] = "They are saved to a file first. Engine off, car in P.";
            lines_[2] = "Press BACK to keep them.";
        }
        if (action == clear_action) {
            if (asked_ && now - asked_ < 60000) return;   // once a minute: a second press changes nothing
            asked_ = now;
            link_.ask("clear", now, true);   // the program, also if the last one looks alive
            link_.tick(now);                 // and the want file now: this page is not in front, it does not tick
            note("clear asked on the clear page");
            lines_[0] = "Clearing started: the units with codes, one by one.";
            lines_[1] = "It stops by itself if the engine runs or the car moves.";
            lines_[2] = "Press BACK to see the result.";
        }
    }
    unsigned lines(unsigned* models, const char** texts, unsigned cap) {
        unsigned n = 0;
        for (; n < line_count && n < cap && lines_[0]; ++n) { models[n] = first_line + n; texts[n] = lines_[n]; }
        return n;
    }
    void select(const SportData&, unsigned* ids) {
        const uint64_t now = page_runtime::now_ms();
        if (link_.tick(now)) record_ = codes::parse(link_.text());
        copy(codes::Models(record_, message(now), record_.have), ids);
    }    void blank(unsigned* ids) { copy(codes::Models(codes::Record(), 0, false), ids); }

private:
    unsigned message(uint64_t now) {
        if (link_.stopped(now)) return 15;
        // "CLEAR ASKED" until the program answers with its clearing (or its refusal)
        if (asked_ && now - asked_ < 8000 && (!record_.have || record_.phase < 6)) return 7;
        if (!record_.have) return 1;
        switch (record_.phase) {
        case 0: return 1;
        case 1: return 2;
        case 2: return record_.count ? 0 : 6;
        case 3: return 3;
        case 4: return 4;
        case 5: return 5;
        case 6: return record_.x >= 1 && record_.x <= 5 ? 9 + unsigned(record_.x) : 0;
        case 7: return 8;
        case 8: return record_.y ? 16 : 9;
        }
        return 0;
    }
    cardiag::Link link_;
    codes::Record record_;
    uint64_t asked_;
    const char* lines_[3];
};
}
#endif
