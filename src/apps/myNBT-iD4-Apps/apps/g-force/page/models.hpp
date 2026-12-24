// SPDX-License-Identifier: GPL-3.0-only
// map the signed axes, directional peaks and controls to installed images
#ifndef APPS_G_FORCE_PAGE_MODELS_HPP
#define APPS_G_FORCE_PAGE_MODELS_HPP
#include "platform/sport-page/images.hpp"
#include "platform/sport-page/samples.hpp"
#include "platform/sport-page/screen.hpp"
#include <stdlib.h>

namespace sport_page {
struct Inputs {
    Sample values[5];
    void set(unsigned i, int value, uint64_t ms) {
        values[i].stamp = ms;
        values[i].value = value;
    }
};

struct Peaks {
    int mg[4];  // left, right, acceleration, braking
};

struct Meter : ImageSet<200, 240> {
    void decimal(unsigned model, unsigned base, int mg, bool valid) {
        const unsigned digits = (mg+5)/10;
        at(model) = base + (valid ? digits/100 : 11);
        at(model+1) = base + (valid ? 12 : 11);
        at(model+2) = base + (valid ? digits/10%10 : 11);
        at(model+3) = base + (valid ? digits%10 : 10);
    }

    void axis(unsigned i, const Sample& sample) {
        const int mg = sample.stamp ? sample.value : 0;
        const unsigned model = 207+5*i;
        decimal(model, 55159, abs(mg), sample.stamp != 0);
        at(model+4) = 55198+4*i + (!sample.stamp ? 0 : mg < -20 ? 1 : mg > 20 ? 2 : 3);
        const int toward_first = i ? mg : -mg;
        at(201+2*i) = 55001+42*i + level(toward_first, 1200, 20);
        at(202+2*i) = 55022+42*i + level(-toward_first, 1200, 20);
    }

    void draw(const Inputs& live, const Peaks& peaks, unsigned* ids) {
        at(200) = 55000;
        axis(0, live.values[0]);
        axis(1, live.values[1]);
        for (unsigned i = 0; i < 4; ++i) {
            const int mg = peaks.mg[i];
            decimal(217+4*i, mg >= 1000 ? 55185 : 55172, mg, mg > 0);
        }
        const Sample& pedal = live.values[2];
        const Sample& wheel = live.values[3];
        const Sample& brake = live.values[4];
        number(233, 55147, 3, pedal.value, pedal.stamp != 0);
        at(205) = 55085 + level(pedal.stamp ? pedal.value : 0, 100, 30);
        const int angle = wheel.stamp ? wheel.value : 0;
        number(236, 55147, 3, (abs(angle)+500)/1000, wheel.stamp != 0);
        at(239) = 55206 + (angle < 0 ? 1 : angle > 0 ? 2 : 0);
        const int steps = level(abs(angle), 180000, 15);
        at(206) = 55131 + (angle < 0 ? -steps : steps);
        at(240) = 55209 + (brake.stamp ? brake.value+1 : 0);
        copy(*this, ids);
    }
};
}
#endif
