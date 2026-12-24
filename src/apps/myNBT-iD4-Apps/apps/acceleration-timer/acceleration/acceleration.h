// SPDX-License-Identifier: GPL-3.0-only
// sample-clock acceleration timing and foreground interval
#ifndef APPS_ACCELERATION_TIMER_ACCELERATION_ACCELERATION_H
#define APPS_ACCELERATION_TIMER_ACCELERATION_ACCELERATION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum AccelerationInterval { ACC_LAUNCH, ACC_100_200, ACC_80_120, ACC_INTERVALS };
enum AccelerationPhase { ACC_WAITING, ACC_RUNNING, ACC_DONE, ACC_ABORTED };
enum AccelerationAbort {
    ACC_NO_ABORT, ACC_GAP, ACC_MISSING, ACC_RANGE, ACC_SLOWING, ACC_STALLED, ACC_TIMEOUT, ACC_RESOLUTION
};
enum { ACC_TRACE_POINTS = 96, ACC_MAX_KMH = 350 };

typedef struct {
    uint32_t elapsed_ms;
    uint16_t kmh;
} AccelerationPoint;

typedef struct {
    uint64_t start_ms, gain_ms, end_ms;
    uint32_t last_ms, best_ms, elapsed_ms;
    uint16_t peak_kmh, count, stride_ms;
    uint8_t phase, reason, new_best;
    AccelerationPoint trace[ACC_TRACE_POINTS];
} AccelerationRun;

typedef struct {
    AccelerationRun runs[ACC_INTERVALS];
    uint64_t sample_ms, zero_ms;
    uint16_t kmh;
    uint8_t seen, valid, armed;
} AccelerationState;

void acceleration_sample(AccelerationState *state, uint64_t stamp_ms, int kmh, int valid);
void acceleration_expire(AccelerationState *state, uint64_t now_ms);
unsigned acceleration_view(const AccelerationState *state, unsigned *lower, unsigned *upper);

#ifdef __cplusplus
}
#endif
#endif
