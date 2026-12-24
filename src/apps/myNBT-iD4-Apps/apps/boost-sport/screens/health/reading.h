// SPDX-License-Identifier: GPL-3.0-only
// present fresh readings in display units
#ifndef APPS_BOOST_SPORT_SCREENS_HEALTH_READING_H
#define APPS_BOOST_SPORT_SCREENS_HEALTH_READING_H
#include "apps/boost-sport/screens/health/health.h"

enum HealthStatus { HEALTH_STALE, HEALTH_FRESH, HEALTH_REFUSED };

typedef struct {
    int actual, target, difference;
    enum HealthStatus actual_status, target_status;
    int paired, saturated;
} HealthComparison;

enum HealthStatus health_status(const HealthState *state, enum HealthChannel channel);
HealthComparison health_compare(const HealthState *state, enum HealthChannel actual);
int health_temperature(const HealthState *state, enum HealthChannel channel);

#endif
