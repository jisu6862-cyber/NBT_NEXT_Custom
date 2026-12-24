// SPDX-License-Identifier: GPL-3.0-only
// the Acceleration screen: times every run in the speed samples and shows the foreground one
#ifndef APPS_ACCELERATION_TIMER_PAGE_RUNS_HPP
#define APPS_ACCELERATION_TIMER_PAGE_RUNS_HPP
#include "apps/acceleration-timer/page/timer.hpp"
#include "platform/sport-page/sport-page.hpp"

namespace sport_page {
class Runs : public Screen {
public:
    Runs() : runs_() {}
    unsigned first() const { return Timer::start; }
    unsigned count() const { return sizeof(Timer().ids) / sizeof(unsigned); }
    void select(const SportData& data, unsigned* ids) {
        Timer target;
        target.select(runs_, data);
        copy(target, ids);
    }
    void blank(unsigned* ids) {
        Timer empty;
        empty.select(AccelerationState(), SportData());
        copy(empty, ids);
    }
    void speed(uint64_t stamp_ms, int kmh, bool valid) { acceleration_sample(&runs_, stamp_ms, kmh, valid); }
    void expire(uint64_t now_ms) { acceleration_expire(&runs_, now_ms); }
    unsigned readings() const { return SPORT_KMH; }
    bool timing() const { return true; }

private:
    AccelerationState runs_;  // last and best stay while the plugin is loaded
};
}
#endif
