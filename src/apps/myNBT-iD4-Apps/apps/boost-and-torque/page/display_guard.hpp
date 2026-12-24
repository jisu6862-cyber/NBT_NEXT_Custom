// SPDX-License-Identifier: GPL-3.0-only
// persistent protection for the first display after installation
#ifndef APPS_BOOST_AND_TORQUE_PAGE_DISPLAY_GUARD_HPP
#define APPS_BOOST_AND_TORQUE_PAGE_DISPLAY_GUARD_HPP
#include "platform/idrive/startup_guard.hpp"
#include <stdint.h>

namespace page_runtime {
struct DisplayPaths {
    const char *directory, *drawing, *temporary, *displayed;

    bool allow(const page_guard::Paths& guard) const {
        if (page_guard::absent(drawing)) return true;
        page_guard::mark(directory, guard.disabled, guard.disabled_tmp);
        return false;
    }
};

class DisplayGuard {
public:
    explicit DisplayGuard(const DisplayPaths& paths)
        : paths_(paths), proven_(access(paths.displayed, F_OK) == 0), active_(false), busy_(false), first_ms_(0) {}

    bool begin() {
        if (proven_) return true;
        if (!active_) active_ = page_guard::mark(paths_.directory, paths_.drawing, paths_.temporary);
        busy_ = active_;
        return active_;
    }

    void leave() {
        // a blur can arrive before updateModel returns
        if (!active_ || busy_) return;
        unlink(paths_.drawing);
        page_guard::sync_directory(paths_.directory);
        active_ = false;
        first_ms_ = 0;
    }

    void finish(bool focused, bool delivered, uint64_t now_ms) {
        busy_ = false;
        if (!focused) leave();
        if (!active_ || !delivered || !now_ms) return;
        if (!first_ms_) first_ms_ = now_ms;
        if (now_ms < first_ms_ + 20000) return;
        if (rename(paths_.drawing, paths_.displayed) != 0) {
            leave();
            return;
        }
        page_guard::sync_directory(paths_.directory);
        proven_ = true;
        active_ = false;
    }
private:
    DisplayPaths paths_;
    bool proven_, active_, busy_;
    uint64_t first_ms_;
};
}
#endif
