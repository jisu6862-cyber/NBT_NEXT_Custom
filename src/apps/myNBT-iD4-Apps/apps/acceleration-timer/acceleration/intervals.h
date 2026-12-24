// SPDX-License-Identifier: GPL-3.0-only
// speed thresholds shared by the timer and its chart
#ifndef APPS_ACCELERATION_TIMER_ACCELERATION_INTERVALS_H
#define APPS_ACCELERATION_TIMER_ACCELERATION_INTERVALS_H

#include "apps/acceleration-timer/acceleration/acceleration.h"

static const uint16_t lower_kmh[ACC_INTERVALS] = {0, 100, 80};
static const uint16_t upper_kmh[ACC_INTERVALS] = {100, 200, 120};

#endif
