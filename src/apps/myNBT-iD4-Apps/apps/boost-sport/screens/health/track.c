// SPDX-License-Identifier: GPL-3.0-only
// rasterize slanted gauge segments with subpixel edge coverage
#include "apps/boost-sport/screens/health/drawing.h"

enum { SUB = 8, SEGMENTS = 16, TRACK_HEIGHT = 18 };

static int position(int value, HealthScale scale, int width)
{
    if (value <= scale.low)
        return 0;
    if (value >= scale.high)
        return width * SUB;
    return (value - scale.low) * width * SUB / (scale.high - scale.low);
}

static void span(unsigned char *row, int left, int end, unsigned rgb, unsigned alpha)
{
    int x;
    for (x = left / SUB; x * SUB < end; ++x) {
        int right = (x + 1) * SUB < end ? (x + 1) * SUB : end;
        int start = x * SUB > left ? x * SUB : left;
        unsigned char *p = row + x * 4;
        unsigned cover = alpha * (right - start) / SUB;
        unsigned under = p[3] * (255 - cover) / 255;
        unsigned total = cover + under;
        if (total) {
            p[0] = ((rgb >> 16) * cover + p[0] * under) / total;
            p[1] = (((rgb >> 8) & 255) * cover + p[1] * under) / total;
            p[2] = ((rgb & 255) * cover + p[2] * under) / total;
            p[3] = total;
        }
    }
}

static void segments(unsigned char *row, int width, int tilt, int level, unsigned rgb, int edge)
{
    int segment;
    for (segment = 0; segment < SEGMENTS; ++segment) {
        int start = segment * width * SUB / SEGMENTS;
        int end = (segment + 1) * width * SUB / SEGMENTS - 3 * SUB;
        span(row, start + tilt, end + tilt, 0x545d6c, edge ? 172 : 70);
        if (level > start) {
            int fill = level < end ? level : end;
            span(row, start + tilt, fill + tilt, rgb, edge ? 242 : 204);
        }
    }
}

void health_track(unsigned char *top, unsigned stride, int width, HealthScale scale, HealthComparison reading)
{
    int y, level = reading.actual_status == HEALTH_FRESH ? position(reading.actual, scale, width) : 0;
    int target = position(reading.target, scale, width);
    for (y = 0; y < TRACK_HEIGHT; ++y) {
        unsigned char *row = top + y * stride;
        int tilt = (TRACK_HEIGHT - y) * 2;
        if (y >= 3 && y < TRACK_HEIGHT - 3)
            segments(row, width, tilt, level, scale.rgb, y == 3);
        if (reading.target_status == HEALTH_FRESH)
            span(row, target + tilt - SUB, target + tilt + SUB, 0xeaedf3, 240);
    }
}
