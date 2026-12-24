// SPDX-License-Identifier: GPL-3.0-only
// collect and render one visit's N55 tuning readings
#ifndef APPS_BOOST_SPORT_SCREENS_HEALTH_HEALTH_H
#define APPS_BOOST_SPORT_SCREENS_HEALTH_HEALTH_H
#include "platform/sport-reader/sport-reader.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum HealthChannel {
    HEALTH_BOOST, HEALTH_BOOST_TARGET, HEALTH_RAIL, HEALTH_RAIL_TARGET,
    HEALTH_LAMBDA, HEALTH_LAMBDA_TARGET, HEALTH_CHARGE, HEALTH_AMBIENT,
    HEALTH_OIL, HEALTH_COOLANT, HEALTH_CHANNELS
};

typedef struct {
    uint64_t stamp_ms;
    int32_t units;
    uint8_t valid, misses, reserved[2];
} HealthValue;

typedef struct {
    HealthValue values[HEALTH_CHANNELS];
    uint64_t now_ms, slot_ms;
    uint32_t slot, scheduled;
} HealthState;

void health_sample(HealthState *state, const SportData *sample, uint64_t stamp_ms);
int health_reply(HealthState *state, unsigned did, const unsigned char *data, unsigned size, uint64_t stamp_ms);
void health_missing(HealthState *state, unsigned did, uint64_t stamp_ms);
unsigned health_next(HealthState *state, uint64_t now_ms);
int health_png(const HealthState *state, unsigned char *png, unsigned capacity);

#ifdef __cplusplus
}
#endif
#endif
