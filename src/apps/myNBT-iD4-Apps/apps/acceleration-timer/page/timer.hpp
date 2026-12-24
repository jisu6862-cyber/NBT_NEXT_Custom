// SPDX-License-Identifier: GPL-3.0-only
// select elapsed tenths, results and trace levels from the sampled run
#ifndef APPS_ACCELERATION_TIMER_PAGE_TIMER_HPP
#define APPS_ACCELERATION_TIMER_PAGE_TIMER_HPP
#include "platform/sport-page/images.hpp"
#include "platform/sport-reader/sport-reader.h"
#include "apps/acceleration-timer/acceleration/acceleration.h"

namespace sport_page {
struct Timer : ImageSet<201, 257> {
    void elapsed(unsigned model, unsigned ms, bool blank) {
        unsigned tenths = (ms + 50) / 100;
        if (tenths > 999) tenths = 999;
        const bool two = tenths >= 100;
        at(model) = blank ? 55012 : 55001 + (two ? tenths / 100 : tenths / 10);
        at(model+1) = blank || !two ? 55012 : 55001 + tenths / 10 % 10;
        at(model+2) = blank || two ? 55621 : 55611 + tenths % 10;
        at(model+3) = blank || !two ? 55621 : 55611 + tenths % 10;
    }

    void result(unsigned model, unsigned base, unsigned ms) {
        const unsigned tenths = (ms + 50) / 100;
        at(model) = base + (ms ? tenths / 10 : 121);
        at(model+1) = base + 122 + (ms ? tenths % 10 : 10);
    }

    void split(const AccelerationState& state, int kmh) {
        const AccelerationRun& run = state.runs[ACC_LAUNCH];
        elapsed(252, state.armed ? 0 : run.elapsed_ms, !state.armed && run.phase == ACC_ABORTED);
        at(256) = status(state, run);
        at(257) = 55101 + level(kmh, 100, 40);
    }

    static unsigned status(const AccelerationState& state, const AccelerationRun& run) {
        const unsigned phases[] = {55605, 55607, run.new_best ? 55609u : 55608u, 55610};
        return state.armed ? 55606 : phases[run.phase];
    }

    static unsigned height(const AccelerationRun& run, unsigned ms, int lower, int range) {
        unsigned i = 1;
        while (i < run.count && run.trace[i].elapsed_ms < ms) ++i;
        const AccelerationPoint& a = run.trace[i-1];
        const AccelerationPoint& b = i < run.count ? run.trace[i] : a;
        const int span = i < run.count ? int(b.elapsed_ms - a.elapsed_ms) : 1;
        const int delta = (a.kmh - lower)*span + (b.kmh - a.kmh)*int(ms - a.elapsed_ms);
        return 2 + level(delta, range*span, 14);
    }

    void chart(const AccelerationRun& run, unsigned lower, unsigned range, bool ready) {
        const unsigned spans_ms[] = {5000, 10000, 20000, 30000, 60000, 120000};
        const unsigned ms = ready ? 0 : run.elapsed_ms;
        // the axis follows the displayed tenths, so a 10.0 s run fills the 10 s axis
        unsigned axis = 0;
        while (axis < 5 && (ms + 50) / 100 * 100 > spans_ms[axis]) ++axis;
        at(212) = 55666 + axis;
        const unsigned count = level(ms, spans_ms[axis], 24);
        for (unsigned i = 0; i < 24; ++i) {
            unsigned id = 55672;
            if (i < count && run.count) {
                const unsigned stamp = count == 1 ? ms : ms*i/(count-1);
                id += height(run, stamp, lower, range);
                if (run.phase == ACC_RUNNING && i+1 == count) id += 16;
            }
            at(213+i) = id;
        }
    }

    void select(const AccelerationState& state, const SportData& data) {
        unsigned lower, upper;
        const unsigned index = acceleration_view(&state, &lower, &upper);
        const AccelerationRun& run = state.runs[index];
        at(201) = 55602 + index;
        at(202) = status(state, run);
        elapsed(203, state.armed ? 0 : run.elapsed_ms, !state.armed && run.phase == ACC_ABORTED);
        const bool valid = (data.valid & SPORT_KMH) && data.kmh >= 0 && data.kmh <= ACC_MAX_KMH;
        number(207, 55017, 3, data.kmh, valid);
        const int kmh = valid ? data.kmh : 0;
        at(210) = 55622 + level(kmh - int(lower), upper-lower, 40);
        at(211) = 55663 + index;
        chart(run, lower, upper-lower, state.armed);
        split(state, kmh);
        for (unsigned i = 0; i < ACC_INTERVALS; ++i) {
            at(237+i) = 55705 + 2*i + (i == index);
            result(240+4*i, 55711, state.runs[i].last_ms);
            result(242+4*i, 55844, state.runs[i].best_ms);
        }
    }
};
}
#endif
