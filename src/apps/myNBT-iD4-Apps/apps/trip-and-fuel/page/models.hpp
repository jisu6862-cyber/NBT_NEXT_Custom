// SPDX-License-Identifier: GPL-3.0-only
// select the installed digit, caption and bar images for each reading
#ifndef APPS_TRIP_AND_FUEL_PAGE_MODELS_HPP
#define APPS_TRIP_AND_FUEL_PAGE_MODELS_HPP
#include "apps/trip-and-fuel/page/values.hpp"
#include "platform/sport-page/images.hpp"

namespace trip {
struct Models : sport_page::ImageSet<32, 70> {
    enum { size = 70 - start + 1 };

    void decimal(unsigned model, unsigned base, unsigned cells, int value, bool valid) {
        number(model, base, cells, value / 10, valid);
        if (valid && value < 0 && value > -10) at(model+1) = base+10;
        at(model+cells) = base+12 + (valid ? (value < 0 ? -value : value) % 10 : 10);
    }

    Models(const Values& v, const SportData& data) {
        const int rate = v.counter.tenths(data);
        const bool moving = (data.valid & SPORT_KMH) && data.kmh >= 5;
        const bool compare = moving && rate >= 0 && v.consumption10.stamp;
        decimal(32, 55001, 3, rate, rate >= 0);
        at(36) = moving ? 55093 : 55094;
        const unsigned lit = level(rate, 200, 40);
        const unsigned blue = compare ? level(v.consumption10.value, 200, 40) : 0;
        // each fill level has one image for each possible blue prefix, including zero
        at(37) = 55138 + lit * (lit+1) / 2 + (blue < lit ? blue : lit);
        at(69) = 56001 + lit;
        number(38, 55001, 2, v.tank.value, v.tank.stamp);
        at(40) = v.reserve.stamp && v.reserve.value ? 55096 : 55095;
        number(41, 55001, 4, v.range.value, v.range.stamp);
        const unsigned tank = level(v.tank.value, 80, 40);
        at(45) = 55097 + tank;
        at(70) = 56042 + tank;
        decimal(46, 55024, 2, v.consumption10.value, v.consumption10.stamp);
        number(49, 55024, 3, (v.kmh10.value+5)/10, v.kmh10.stamp);
        number(52, 55024, 6, v.distance.km(), v.distance.known());
        const bool cold = v.exterior10.stamp && v.exterior10.value <= 30;
        decimal(58, cold ? 55070 : 55047, 3, v.exterior10.value, v.exterior10.stamp);
        number(62, 55047, 3, v.percent.value, v.percent.stamp);
        decimal(65, 55047, 3, v.interior10.value, v.interior10.stamp);
    }
};
}
#endif
