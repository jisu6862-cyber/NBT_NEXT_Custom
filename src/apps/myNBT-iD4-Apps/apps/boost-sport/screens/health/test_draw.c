// SPDX-License-Identifier: GPL-3.0-only
// render the four preview states and exercise bounded PNG encoding
#include "apps/boost-sport/screens/health/health.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char png[128 * 1024];

static void signal(HealthState *state, unsigned did, unsigned raw, unsigned size, uint64_t stamp_ms)
{
    unsigned char data[] = {size == 1 ? raw : raw >> 8, raw & 255};
    assert(health_reply(state, did, data, size, stamp_ms));
}

static HealthState frame(const unsigned raw[8], int oil, int coolant)
{
    const unsigned dids[] = {0x4201, 0x4205, 0x4ab0, 0x58ef, 0x4ac4, 0x582c, 0x5816, 0x580f};
    const unsigned times_ms[] = {3, 312, 571, 820, 1128, 1393, 1651, 1904};
    HealthState state = {.now_ms = 0};
    unsigned i;
    for (i = 0; i < 8; ++i)
        signal(&state, dids[i], raw[i], i == 7 ? 1 : 2, times_ms[i]);
    SportData cds = {.oil = oil, .coolant = coolant, .valid = SPORT_OIL | SPORT_COOLANT};
    health_sample(&state, &cds, 2114);
    return state;
}

static void write_frame(const char *name, int size)
{
    FILE *file = fopen(name, "wb");
    assert(file && fwrite(png, 1, size, file) == (size_t)size && fclose(file) == 0);
}

static int encode(const HealthState *state)
{
    int size = health_png(state, png, sizeof png);
    assert(size > 0 && size < (int)sizeof png);
    return size;
}

static int previews(void)
{
    const unsigned load[] = {25600, 28288, 57600, 36200, 38000, 3441, 3400, 120};
    const unsigned idle[] = {25600, 12800, 25600, 10200, 10000, 4110, 4096, 109};
    const unsigned max[] = {25600, 34816, 65535, 38800, 39200, 3360, 3318, 131};
    const char *names[] = {"load.png", "idle.png", "unavailable.png", "max.png"};
    HealthState states[] = {frame(load, 108, 96), frame(idle, 103, 99), frame(load, 108, 96), frame(max, 109, 97)};
    int peak = 0;
    health_missing(&states[2], 0x4ac4, 4030);
    health_missing(&states[2], 0x4ac4, 5580);
    health_missing(&states[2], 0x4ac4, 7260);
    health_missing(&states[2], 0x580f, 4500);
    health_missing(&states[2], 0x580f, 8000);
    health_missing(&states[2], 0x580f, 11310);
    signal(&states[2], 0x58ef, 35000, 2, 11400);
    signal(&states[2], 0x582c, 4100, 2, 11756);
    SportData cds = {.oil = 105, .valid = SPORT_OIL};
    health_sample(&states[2], &cds, 11943);
    for (unsigned i = 0; i < 4; ++i) {
        int size = encode(&states[i]);
        write_frame(names[i], size);
        printf("%s %d bytes\n", names[i], size);
        if (size > peak)
            peak = size;
    }
    return peak;
}

static uint32_t next_raw(uint32_t *seed)
{
    *seed = 1664525u * *seed + 1013904223u;
    return *seed >> 16;
}

static void stress(int peak)
{
    unsigned raw[8], i, j;
    uint32_t seed = 198721;
    HealthState worst = {.now_ms = 0};
    int largest = 0;
    for (i = 0; i < 516; ++i) {
        for (j = 0; j < 8; ++j)
            raw[j] = i == 0 ? 0 : i < 4 ? 65535 : next_raw(&seed);
        if (i == 2)
            raw[0] = 0;
        if (i == 3)
            raw[1] = 0;
        raw[7] &= 255;
        HealthState state = frame(raw, (int)(next_raw(&seed) % 241) - 40, 188);
        int size = encode(&state);
        if (size > largest) {
            largest = size;
            worst = state;
        }
    }
    write_frame("stress.png", encode(&worst));
    printf("516 stress frames, largest %d bytes (%d bytes across previews and stress)\n",
           largest, largest > peak ? largest : peak);
}

int main(void)
{
    HealthState state = {.now_ms = 0};
    assert(!health_png(0, png, sizeof png) && !health_png(&state, 0, sizeof png));
    assert(!health_png(&state, png, 57));
    int size = encode(&state);
    assert(!health_png(&state, png, size - 1));
    assert(health_png(&state, png, size) == size);
    write_frame("empty.png", size);
    stress(previews());
    assert(encode(&state) == size);
    return 0;
}
