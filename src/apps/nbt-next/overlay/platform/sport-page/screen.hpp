// SPDX-License-Identifier: GPL-3.0-only
// what one app shows on a Sport page; the page calls it under its lock
#ifndef PLATFORM_SPORT_PAGE_SCREEN_HPP
#define PLATFORM_SPORT_PAGE_SCREEN_HPP
#include "platform/sport-reader/sport-reader.h"
#include <stdint.h>

namespace sport_page {
enum { max_images = 60, max_feeds = 8 };

struct Feed {
    const char* property;
    unsigned interval_ms, quiet_ms;
    bool log_text;
};

class Screen {
public:
    // the image models from first() on, at most max_images of them
    virtual unsigned first() const = 0;
    virtual unsigned count() const = 0;
    virtual void select(const SportData&, unsigned* ids) = 0;
    // the images of an empty page, which the description installs
    virtual void blank(unsigned* ids) = 0;
    virtual unsigned readings() const { return SPORT_ALL; }
    virtual const Feed* feed(unsigned) const { return 0; }
    virtual void deliver(unsigned, const char*, uint64_t) {}
    virtual void enter() {}
    // cardiag 12-24: the page lost the focus (its want file is gone by now)
    virtual void left() {}
    // a short program in the app's folder that the page starts once per visit, after the first panel
    virtual const char* program() const { return 0; }
    virtual void speed(uint64_t, int, bool) {}
    virtual void expire(uint64_t) {}
    // a screen that times a run asks CDS for a steady speed more often
    virtual bool timing() const { return false; }
    // cardiag (2026-12-18): a screen with toolbar buttons gets their presses, 21 (the first) and 22 (the second)
    virtual bool buttons() const { return false; }
    virtual void press(unsigned) {}
    // cardiag: raActions of the app's Option pages, which come while another state of the app is in front. The i-th
    // (0 ends the list) goes to press() as well, then lines() names text models to fill: models[k] gets texts[k]
    virtual unsigned option(unsigned) const { return 0; }
    // cardiag 12-24: the popupEvent an option action opens (shown = true) or closes, 0 none
    virtual unsigned window(unsigned /*action*/, bool& /*shown*/) const { return 0; }
    virtual unsigned lines(unsigned*, const char**, unsigned) { return 0; }

protected:
    ~Screen() {}
};

// copies the ids of a selected image set for the page
template<class Set> void copy(const Set& set, unsigned* ids) {
    for (unsigned i = 0; i < sizeof set.ids / sizeof set.ids[0]; ++i) ids[i] = set.ids[i];
}
}
#endif
