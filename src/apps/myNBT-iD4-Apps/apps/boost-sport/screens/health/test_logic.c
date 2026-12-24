// SPDX-License-Identifier: GPL-3.0-only
// verify decoding, reply age, missing readings and the request schedule
#include "apps/boost-sport/screens/health/reading.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

static void reply(HealthState *state, unsigned did, unsigned raw, uint64_t stamp_ms)
{
    unsigned char payload[] = {raw >> 8, raw & 255};
    assert(health_reply(state, did, payload, 2, stamp_ms));
}

static void examples(void)
{
    HealthState state = {.now_ms = 0};
    reply(&state, 0x4201, 25600, 13);
    reply(&state, 0x4205, 28160, 381);
    reply(&state, 0x4ab0, 57600, 702);
    HealthComparison boost = health_compare(&state, HEALTH_BOOST);
    assert(boost.actual == 120 && boost.target == 125 && boost.difference == -5 && boost.paired);
    assert(state.values[HEALTH_BOOST].units == 56320 && !boost.saturated);
    reply(&state, 0x58ef, 36000, 1003);
    reply(&state, 0x4ac4, 38000, 1310);
    HealthComparison rail = health_compare(&state, HEALTH_RAIL);
    assert(rail.actual == 180 && rail.target == 190 && rail.difference == -10 && rail.paired);
    reply(&state, 0x582c, 3441, 1661);
    reply(&state, 0x5816, 3400, 2059);
    HealthComparison lambda = health_compare(&state, HEALTH_LAMBDA);
    assert(lambda.actual == 84 && lambda.target == 83 && lambda.difference == 1 && lambda.paired);
    assert(health_reply(&state, 0x580f, (unsigned char[]){120}, 1, 2374));
    assert(health_temperature(&state, HEALTH_CHARGE) == 42);
    assert(health_reply(&state, 0x580f, (unsigned char[]){0}, 1, 2670));
    assert(health_temperature(&state, HEALTH_CHARGE) == -48);
    assert(health_reply(&state, 0x580f, (unsigned char[]){255}, 1, 2973));
    assert(state.values[HEALTH_CHARGE].units == 573 && health_temperature(&state, HEALTH_CHARGE) == 143);
}

static void schedule(void)
{
    const unsigned dids[] = {0x58ef, 0x4ac4, 0x582c, 0x5816, 0x4205, 0x4ab0, 0x580f, 0x4201};
    const unsigned expected[] = {8, 6, 8, 4, 6, 4, 3, 1};
    HealthState state = {.now_ms = 0};
    unsigned previous = 0, cycle, slot, i;
    for (cycle = 0; cycle < 2; ++cycle) {
        unsigned counts[8] = {0};
        for (slot = 0; slot < 40; ++slot) {
            uint64_t now_ms = cycle * 10000 + slot * 250;
            unsigned did = health_next(&state, now_ms);
            assert((slot == 0) == (did == 0x4201));
            for (i = 0; i < 8 && did != dids[i]; ++i) {}
            assert(i < 8);
            if (i < 6 && i % 2)
                assert(previous == dids[i - 1]);
            ++counts[i];
            assert(health_next(&state, now_ms + 249) == 0);
            previous = did;
        }
        for (i = 0; i < 8; ++i)
            assert(counts[i] == expected[i]);
    }
    assert(health_next(&state, 30019) == 0x4201);
    assert(health_next(&state, 30020) == 0 && health_next(&state, 30300) == 0x582c);
}

static void refusal(void)
{
    HealthState state = {.now_ms = 0};
    const unsigned char pair[] = {0, 0};
    health_missing(&state, 0x4201, 0);
    health_missing(&state, 0x4201, 7);
    assert(!health_reply(&state, 0x4201, pair, 1, 10));
    assert(!health_reply(&state, 0x580f, pair, 2, 10));
    assert(!health_reply(&state, 0x4201, 0, 2, 10));
    reply(&state, 0x4201, 1, 11);
    health_missing(&state, 0x4201, 23);
    assert(health_status(&state, HEALTH_AMBIENT) == HEALTH_FRESH);
    health_missing(&state, 0x4201, 47);
    health_missing(&state, 0x4201, 83);
    assert(health_status(&state, HEALTH_AMBIENT) == HEALTH_REFUSED);
    assert(!health_reply(&state, 0x4201, pair, 2, 91));
    assert(health_next(&state, 100) == 0 && health_next(&state, 349) == 0);
    assert(health_next(&state, 350) == 0x582c);
    for (unsigned slot = 2; slot < 40; ++slot)
        assert(health_next(&state, 100 + 250 * slot) != 0x4201);
    assert(health_next(&state, 10100) == 0);
}

static void gaps(void)
{
    HealthState state = {.now_ms = 0};
    SportData cds = {.oil = -40, .coolant = 200, .valid = SPORT_OIL | SPORT_COOLANT};
    health_sample(&state, &cds, 60);
    reply(&state, 0x4205, 28160, 72);
    reply(&state, 0x4ab0, 65535, 672);
    HealthComparison boost = health_compare(&state, HEALTH_BOOST);
    assert(boost.actual_status == HEALTH_STALE && boost.paired && boost.saturated && boost.difference == -36);
    reply(&state, 0x4ab0, 65535, 673);
    assert(!health_compare(&state, HEALTH_BOOST).paired);
    health_sample(&state, 0, 3060);
    assert(health_status(&state, HEALTH_OIL) == HEALTH_FRESH);
    health_sample(&state, 0, 3061);
    assert(health_status(&state, HEALTH_OIL) == HEALTH_STALE);
    cds.oil = INT_MAX;
    cds.valid = SPORT_OIL;
    health_sample(&state, &cds, 3901);
    assert(health_status(&state, HEALTH_OIL) == HEALTH_STALE);
    assert(health_status(&state, HEALTH_COOLANT) == HEALTH_STALE);
    reply(&state, 0x4205, 65535, 3905);
    reply(&state, 0x4ab0, 65535, 4051);
    reply(&state, 0x4201, 0, 4213);
    boost = health_compare(&state, HEALTH_BOOST);
    assert(boost.actual == 512 && boost.target == 256 && boost.difference == 256);
    health_sample(&state, 0, 8905);
    assert(health_compare(&state, HEALTH_BOOST).paired);
    health_sample(&state, 0, 8906);
    assert(!health_compare(&state, HEALTH_BOOST).paired);
    assert(health_status(&state, HEALTH_BOOST_TARGET) == HEALTH_FRESH);
}

static void recorded_oil(void)
{
    HealthState state = {.now_ms = 0};
    const unsigned char frame[] = {0x62, 0x44, 0x02, 0x00, 0xba};
    SportData cds = {.oil = 92, .valid = SPORT_OIL};
    health_sample(&state, &cds, 199);
    assert(!health_reply(&state, frame[1] * 256 + frame[2], frame + 3, 2, 402));
    assert(health_temperature(&state, HEALTH_OIL) == 92 && state.values[HEALTH_OIL].stamp_ms == 199);
}

int main(void)
{
    examples();
    schedule();
    refusal();
    gaps();
    recorded_oil();
    puts("Health logic: decoding, schedule, refusal, CDS routing and age checks passed");
    return 0;
}
