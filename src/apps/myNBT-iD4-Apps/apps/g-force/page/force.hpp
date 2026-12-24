// SPDX-License-Identifier: GPL-3.0-only
// signed motion and driver inputs from the four CDS subscriptions
#ifndef APPS_G_FORCE_PAGE_FORCE_HPP
#define APPS_G_FORCE_PAGE_FORCE_HPP
#include "apps/g-force/page/models.hpp"
#include "platform/sport-page/sport-page.hpp"
#include "platform/sport-page/value.hpp"
#include <limits.h>

namespace sport_page {
class Force : public Screen {
public:
    Force() : live_(), peaks_(), noted_(), rejects_(), brake_seen_(0) {}
    unsigned first() const { return Meter::start; }
    unsigned count() const { return sizeof(Meter().ids) / sizeof(unsigned); }
    unsigned readings() const { return 0; }
    const Feed* feed(unsigned i) const {
        static const Feed specs[] = {
            {"driving.acceleration", 100, 500, true}, {"driving.acceleratorPedal", 100, 500, true},
            {"driving.steeringWheel", 100, 500, true}, {"driving.brakeContact", 100, 500, true}
        };
        return i < 4 ? specs+i : 0;
    }

    void enter() { live_ = Inputs(); }
    void expire(uint64_t now_ms) {
        for (unsigned i = 0; i < 5; ++i) {
            uint64_t& stamp = live_.values[i].stamp;
            if (stamp > now_ms || now_ms - stamp > 1500) stamp = 0;
        }
    }

    void deliver(unsigned i, const char* text, uint64_t ms) {
        if (!feed(i)) return;
        if (!ms) text = 0;
        int64_t n, error;
        bool accepted = false;
        switch (i) {
        case 0: {
            const bool lateral = axis(0, text, ms);
            accepted = axis(1, text, ms) && lateral;
            break;
        }
        case 1:
            live_.set(2, 0, 0);
            if (cds::thousandths(text, "acceleratorPedal", "position", n) && n >= 0 && n <= 100000 && !(n % 1000)) {
                live_.set(2, int(n / 1000), ms);
                accepted = true;
                extreme(4, int(n / 1000), 10, text, ms);
            }
            break;
        case 2:
            live_.set(3, 0, 0);
            if (cds::thousandths(text, "steeringWheel", "error", error) && !error &&
                cds::thousandths(text, "steeringWheel", "angle", n) && n >= -999000 && n <= 999000) {
                live_.set(3, int(n) * steering_sign, ms);
                accepted = true;
                extreme(5, abs(int(n)) / 1000, 45, text, ms);
            }
            break;
        case 3:
            live_.set(4, 0, 0);
            if (cds::thousandths(text, "brakeContact", 0, n) && !(n % 1000) &&
                n / 1000 >= INT_MIN && n / 1000 <= INT_MAX) {
                live_.set(4, n != 0, ms);
                accepted = true;
                const unsigned state = n ? 2 : 1;
                if (!(brake_seen_ & state)) write(text, ms);
                brake_seen_ |= state;
            }
        }
        if (!accepted && text && rejects_[i] < rejected_lines) {
            ++rejects_[i];
            write(text, ms);
        }
    }

    void select(const SportData&, unsigned* ids) { Meter().draw(live_, peaks_, ids); }
    void blank(unsigned* ids) { Meter().draw(Inputs(), Peaks(), ids); }

private:
    enum { lateral_sign = 1, longitudinal_sign = 1, steering_sign = -1, rejected_lines = 10 };
    Inputs live_;
    Peaks peaks_;
    int noted_[6];  // the four g directions, pedal percent, steering degrees
    unsigned rejects_[4], brake_seen_;

    bool axis(unsigned i, const char* text, uint64_t ms) {
        const int gravity_mm_s2 = 9807;
        int64_t raw;
        live_.set(i, 0, 0);
        if (!cds::thousandths(text, "acceleration", i ? "longitudinal" : "lateral", raw) ||
            raw < -2 * gravity_mm_s2 || raw > 2 * gravity_mm_s2) return false;
        const int signed_raw = int(raw) * (i ? longitudinal_sign : lateral_sign);
        const int magnitude = (abs(signed_raw) * 1000 + gravity_mm_s2/2) / gravity_mm_s2;
        live_.set(i, signed_raw < 0 ? -magnitude : magnitude, ms);
        const unsigned direction = 2*i + (i ? signed_raw < 0 : signed_raw > 0);
        if (signed_raw && magnitude > peaks_.mg[direction]) peaks_.mg[direction] = magnitude;
        if (signed_raw) extreme(direction, magnitude, 50, text, ms);
        return true;
    }

    // evidence for a first drive, bounded per load: the text of each new extreme and the first rejected texts
    void extreme(unsigned slot, int value, int step, const char* text, uint64_t ms) {
        if (value < noted_[slot] + step) return;
        noted_[slot] = value;
        write(text, ms);
    }

    void write(const char* text, uint64_t ms) {
        if (!text || !ms) return;
        char line[156];
        snprintf(line, sizeof line, "%llu ms %.120s", (unsigned long long)ms, text);
        page_runtime::log(files.page_log, line);
    }
};
}
#endif
