// SPDX-License-Identifier: GPL-3.0-only
// draw a comparison track with a slanted target marker
#ifndef APPS_BOOST_SPORT_SCREENS_HEALTH_DRAWING_H
#define APPS_BOOST_SPORT_SCREENS_HEALTH_DRAWING_H
#include "apps/boost-sport/screens/health/reading.h"

typedef struct {
    int low, high;
    unsigned rgb;
} HealthScale;

void health_track(unsigned char *top, unsigned stride, int width, HealthScale scale, HealthComparison reading);
#endif
