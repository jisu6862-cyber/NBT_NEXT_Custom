// SPDX-License-Identifier: GPL-3.0-only
// compose the health tiles and encode one transparent PNG frame
#include "apps/boost-sport/screens/health/drawing.h"
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#include "apps/boost-sport/screens/health/artwork.h"

enum { BIG_OFFSET = IMAGE_BYTES, TEMP_OFFSET = BIG_OFFSET + 12 * BIG_W * BIG_H * 4,
       SMALL_OFFSET = TEMP_OFFSET + 12 * TEMP_W * TEMP_H * 4,
       NA_OFFSET = SMALL_OFFSET + 16 * SMALL_W * SMALL_H * 4, MAX_OFFSET = NA_OFFSET + NA_W * NA_H * 4 };

static unsigned char artwork[PIXEL_BYTES], pixels[IMAGE_BYTES];
static int loaded;

static void tile(int x, int y, int w, int h, unsigned offset, int width)
{
    const unsigned char *src = artwork + offset;
    unsigned char *dst = pixels + y * ROW_BYTES + 1 + x * 4;
    int row;
    for (row = 0; row < h; ++row) {
        memcpy(dst, src, width * 4);
        src += w * 4;
        dst += ROW_BYTES;
    }
}

static void number(char text[16], int value, enum HealthStatus status, int decimals, int sign)
{
    if (status != HEALTH_FRESH) {
        strcpy(text, status == HEALTH_REFUSED ? "n/a" : "--");
        return;
    }
    const char *prefix = value < 0 ? "-" : sign && value > 0 ? "+" : "";
    unsigned mag = value < 0 ? -value : value;
    if (decimals)
        snprintf(text, 16, "%s%u.%02u", prefix, mag / 100, mag % 100);
    else
        snprintf(text, 16, "%s%u", prefix, mag);
}

static void large(int x, int y, const char *text, int temp)
{
    int w = temp ? TEMP_W : BIG_W, h = temp ? TEMP_H : BIG_H;
    int offset = temp ? TEMP_OFFSET : BIG_OFFSET;
    for (; *text; ++text) {
        int ch = *text == '-' ? 10 : *text == '.' ? 11 : *text - '0';
        int width = ch == 11 ? 14 : w;
        tile(x, y, w, h, offset + ch * w * h * 4, width);
        x += width;
    }
}

static void small(int x, int y, const char *text)
{
    const char symbols[] = "0123456789-.+/na";
    for (; *text; ++text) {
        unsigned glyph = strchr(symbols, *text) - symbols;
        int width = small_widths[glyph];
        tile(x, y, SMALL_W, SMALL_H, SMALL_OFFSET + glyph * SMALL_W * SMALL_H * 4, width);
        x += width + 2;
    }
}

static void plot(const HealthState *state, enum HealthChannel channel, int x, int y, HealthScale scale)
{
    HealthComparison reading = health_compare(state, channel);
    int decimals = channel != HEALTH_RAIL;
    char text[16];
    number(text, reading.actual, reading.actual_status, decimals, 0);
    if (reading.actual_status == HEALTH_REFUSED)
        tile(x, y + 45, NA_W, NA_H, NA_OFFSET, NA_W);
    else
        large(x, y + 45, text, 0);
    number(text, reading.target, reading.target_status, decimals, 0);
    small(x + 67, y + 128, text);
    if (reading.saturated)
        tile(x + 143, y + 128, 3 * SMALL_W, SMALL_H, MAX_OFFSET, 3 * SMALL_W);
    number(text, reading.difference, reading.paired ? HEALTH_FRESH : HEALTH_STALE, decimals, 1);
    small(x + 302, y + 128, text);
    unsigned char *track = pixels + (y + TRACK_Y) * ROW_BYTES + 1 + (x + TRACK_X) * 4;
    health_track(track, ROW_BYTES, TRACK_WIDTH, scale, reading);
}

static void temperature(const HealthState *state, enum HealthChannel channel, int y)
{
    enum HealthStatus status = health_status(state, channel);
    char text[16];
    number(text, health_temperature(state, channel), status, 0, 0);
    if (status == HEALTH_REFUSED) {
        int offset = NA_OFFSET + ((NA_H - TEMP_H) / 2) * NA_W * 4;
        tile(921 - NA_W, y - TEMP_H / 2, NA_W, TEMP_H, offset, NA_W);
    } else {
        large(909 - (int)strlen(text) * TEMP_W, y - 18, text, 1);
    }
}

#include "platform/picture/encode/encode.h"

int health_png(const HealthState *state, unsigned char *png, unsigned capacity)
{
    if (!state || !png || capacity <= 57)
        return 0;
    if (!loaded) {
        uLongf bytes = sizeof artwork;
        loaded = uncompress(artwork, &bytes, health_art, ART_BYTES) == Z_OK && bytes == sizeof artwork;
        if (!loaded)
            return 0;
    }
    memcpy(pixels, artwork, IMAGE_BYTES);
    plot(state, HEALTH_BOOST, 24, 0, (HealthScale){-100, 300, 0x2ab2fc});
    plot(state, HEALTH_RAIL, 536, 0, (HealthScale){0, 330, 0xff9e2a});
    plot(state, HEALTH_LAMBDA, 24, 190, (HealthScale){60, 140, 0x36dc63});
    temperature(state, HEALTH_CHARGE, 225);
    temperature(state, HEALTH_OIL, 276);
    temperature(state, HEALTH_COOLANT, 327);
    return encode_image(png, capacity);
}
