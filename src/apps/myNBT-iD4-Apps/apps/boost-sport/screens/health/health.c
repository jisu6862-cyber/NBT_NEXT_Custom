// SPDX-License-Identifier: GPL-3.0-only
// decode DME replies and schedule single requests for the visit
#include "apps/boost-sport/screens/health/reading.h"

enum { SLOT_MS = 250, SLOTS = 40, MAX_MISSES = 3, CDS_PERIOD_MS = 1000 };

static const struct {
    unsigned did, per_cycle;
} channels[] = {
    {0x4205, 6}, {0x4ab0, 4}, {0x58ef, 8}, {0x4ac4, 6},
    {0x582c, 8}, {0x5816, 4}, {0x580f, 3}, {0x4201, 1}
};

static const uint8_t schedule[SLOTS] = {
    HEALTH_AMBIENT, HEALTH_LAMBDA, HEALTH_BOOST, HEALTH_BOOST_TARGET, HEALTH_RAIL, HEALTH_RAIL_TARGET,
    HEALTH_CHARGE, HEALTH_LAMBDA, HEALTH_LAMBDA_TARGET, HEALTH_BOOST, HEALTH_RAIL, HEALTH_RAIL_TARGET,
    HEALTH_LAMBDA, HEALTH_BOOST, HEALTH_BOOST_TARGET, HEALTH_RAIL, HEALTH_RAIL_TARGET,
    HEALTH_LAMBDA, HEALTH_LAMBDA_TARGET, HEALTH_CHARGE,
    HEALTH_RAIL, HEALTH_LAMBDA, HEALTH_BOOST, HEALTH_BOOST_TARGET, HEALTH_RAIL, HEALTH_RAIL_TARGET,
    HEALTH_LAMBDA, HEALTH_LAMBDA_TARGET, HEALTH_BOOST, HEALTH_RAIL, HEALTH_RAIL_TARGET,
    HEALTH_LAMBDA, HEALTH_CHARGE, HEALTH_RAIL, HEALTH_BOOST, HEALTH_BOOST_TARGET,
    HEALTH_LAMBDA, HEALTH_LAMBDA_TARGET, HEALTH_RAIL, HEALTH_RAIL_TARGET
};

static HealthValue *reading(HealthState *state, unsigned did, unsigned *index)
{
    unsigned i;
    for (i = 0; i < sizeof channels / sizeof channels[0]; ++i) {
        if (channels[i].did == did) {
            *index = i;
            return &state->values[i];
        }
    }
    return 0;
}

static void advance(HealthState *state, uint64_t stamp_ms)
{
    if (stamp_ms > state->now_ms)
        state->now_ms = stamp_ms;
}

static int32_t decode(unsigned index, const unsigned char *data)
{
    int32_t raw;
    if (index == HEALTH_CHARGE)
        return data[0] * 3 - 192;
    raw = data[0] * 256 + data[1];
    return index == HEALTH_BOOST ? raw * 2 : raw;
}

int health_reply(HealthState *state, unsigned did, const unsigned char *data, unsigned size, uint64_t stamp_ms)
{
    unsigned index;
    HealthValue *value = reading(state, did, &index);
    if (!value || !data || size != (index == HEALTH_CHARGE ? 1u : 2u) ||
        stamp_ms < value->stamp_ms || value->misses >= MAX_MISSES)
        return 0;
    advance(state, stamp_ms);
    *value = (HealthValue){stamp_ms, decode(index, data), 1, 0, {0, 0}};
    return 1;
}

void health_missing(HealthState *state, unsigned did, uint64_t stamp_ms)
{
    unsigned index;
    HealthValue *value = reading(state, did, &index);
    if (!value || stamp_ms < value->stamp_ms || value->misses >= MAX_MISSES)
        return;
    advance(state, stamp_ms);
    ++value->misses;
}

static void sample_temperature(HealthValue *value, int degrees_c, int valid, uint64_t stamp_ms)
{
    if (stamp_ms < value->stamp_ms)
        return;
    if (!valid || degrees_c < -40 || degrees_c > 200)
        *value = (HealthValue){stamp_ms, 0, 0, 0, {0, 0}};
    else
        *value = (HealthValue){stamp_ms, degrees_c, 1, 0, {0, 0}};
}

void health_sample(HealthState *state, const SportData *sample, uint64_t stamp_ms)
{
    advance(state, stamp_ms);
    if (!sample)
        return;
    sample_temperature(&state->values[HEALTH_OIL], sample->oil, sample->valid & SPORT_OIL, stamp_ms);
    sample_temperature(&state->values[HEALTH_COOLANT], sample->coolant, sample->valid & SPORT_COOLANT, stamp_ms);
}

unsigned health_next(HealthState *state, uint64_t now_ms)
{
    unsigned channel;
    advance(state, now_ms);
    if (state->scheduled && (now_ms < state->slot_ms || now_ms - state->slot_ms < SLOT_MS))
        return 0;
    state->scheduled = 1;
    state->slot_ms = now_ms;
    channel = schedule[state->slot];
    state->slot = (state->slot + 1) % SLOTS;
    return state->values[channel].misses < MAX_MISSES ? channels[channel].did : 0;
}

enum HealthStatus health_status(const HealthState *state, enum HealthChannel channel)
{
    const HealthValue *value = &state->values[channel];
    unsigned max_age_ms = channel < HEALTH_OIL ? 3 * SLOT_MS * SLOTS / channels[channel].per_cycle :
                          3 * CDS_PERIOD_MS;
    if (value->misses >= MAX_MISSES)
        return HEALTH_REFUSED;
    if (!value->valid || state->now_ms - value->stamp_ms > max_age_ms)
        return HEALTH_STALE;
    return HEALTH_FRESH;
}
