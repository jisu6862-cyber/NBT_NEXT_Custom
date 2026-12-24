// SPDX-License-Identifier: GPL-3.0-only
// the Trip and Fuel screen and its eight additional CDS subscriptions
#ifndef APPS_TRIP_AND_FUEL_PAGE_TRIP_HPP
#define APPS_TRIP_AND_FUEL_PAGE_TRIP_HPP
#include "apps/trip-and-fuel/home.h"
#include "apps/trip-and-fuel/page/models.hpp"
#include "platform/sport-page/sport-page.hpp"

namespace sport_page {
class Trip : public Screen {
public:
    Trip() : values_() {}
    unsigned first() const { return trip::Models::start; }
    unsigned count() const { return trip::Models::size; }
    unsigned readings() const { return SPORT_KMH; }
    const char* program() const { return TRIP_PROGRAM; }
    const Feed* feed(unsigned i) const {
        static const Feed feeds[] = {
            {"engine.consumption", 1000, 1100, true},
            {"sensors.fuel", 1000, 2000, true},
            {"driving.averageConsumption", 1000, 2000, true},
            {"driving.averageSpeed", 1000, 2000, true},
            {"driving.odometer", 1000, 2000, true},
            {"sensors.temperatureExterior", 1000, 2000, true},
            {"sensors.battery", 1000, 2000, true},
            {"sensors.temperatureInterior", 1000, 2000, true}
        };
        return i < max_feeds ? feeds+i : 0;
    }
    void enter() { values_ = trip::Values(); }
    void deliver(unsigned i, const char* text, uint64_t ms) { values_.deliver(i, text, ms); }
    void expire(uint64_t ms) {
        values_.expire(ms);
        values_.distance.poll(ms);
    }
    void select(const SportData& data, unsigned* ids) { copy(trip::Models(values_, data), ids); }
    void blank(unsigned* ids) { copy(trip::Models(trip::Values(), SportData()), ids); }

private:
    trip::Values values_;
};
}
#endif
