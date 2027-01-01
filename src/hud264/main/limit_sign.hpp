// limit_sign.hpp - the camera's speed limit as a red ring sign on the 6WA HUD (hud264, user 2026-12-11)
//
// While a camera with a known limit is on (Android Auto's camera alert during guidance, or the police list by GPS alone),
// the guidance picture is taken down and this sign takes the arrow's place (the profile's glyph box, 46 x 46 on the
// measured 126 x 77 field): a ring and the number, both in colour 6 (red: the user's pick in the parked colour sweep of
// 2026-12-11 07:19). The HUD shows black as nothing, so the ring is a colour-6 disc with a black (kCut) disc inside and
// the inside stays empty.
//   HUD264_LIMIT_SIGN=0      no sign (the picture stays; the road text still says 제한NN)
//   HUD264_LIMIT_COLOUR=N    the ring's colour (default 6)
//   HUD264_LIMIT_INK=N       the number's colour (default: the ring's)
//   HUD264_LIMIT_TEST=NN     parked tests: this limit always
#ifndef HUD264_LIMIT_SIGN_HPP
#define HUD264_LIMIT_SIGN_HPP

#include <stdlib.h>

#include "cluster/hud_bmw.hpp"
#include "cluster/hudterm_digits.hpp"
#include "cluster/hudterm_junction.hpp"

namespace nbt {
namespace kombinav {

extern volatile int g_hud264LimitKmh;   // 0 = no sign; set by hud264_main.cpp

inline int limitEnvInt(const char* name, int fallback) {
    const char* c = getenv(name);
    return c && *c ? atoi(c) : fallback;
}

inline uint8_t signColour() { const int m = hudMenu().sign(); return (uint8_t)(m ? m : limitEnvInt("HUD264_LIMIT_COLOUR", 6)); }

inline bool limitSignOn() { return limitEnvInt("HUD264_LIMIT_SIGN", 1) != 0; }

// g_hud264LimitKmh == kCameraIcon: no number, a speed-camera picture in the BMW navigation's style (user 2026-12-13:
// the police list's limits did not match often enough; the phone's camera alone, the picture instead of the ring)
static const int kCameraIcon = 1;

// the sign is due for this limit (the display takes its picture down for it)
inline bool limitSignDue(int kmh) { return (kmh == kCameraIcon || (kmh >= 5 && kmh <= 199)) && limitSignOn(); }

inline void limitDisc(int cx, int cy, int r, uint8_t colour, hudterm::Picture& pic) {
    hudterm::Item it;
    it.colour = colour;
    it.width = hudterm::kNoWidth;
    it.poly.type = hudterm::kPolygon;
    // cos, sin x 10000 at 28 steps: a table, as the car's libm has no sincos (which g++ makes of cos + sin)
    static const int16_t k[28][2] = {
        {10000,0}, {9749,2225}, {9010,4339}, {7818,6235}, {6235,7818}, {4339,9010}, {2225,9749}, {0,10000},
        {-2225,9749}, {-4339,9010}, {-6235,7818}, {-7818,6235}, {-9010,4339}, {-9749,2225}, {-10000,0},
        {-9749,-2225}, {-9010,-4339}, {-7818,-6235}, {-6235,-7818}, {-4339,-9010}, {-2225,-9749}, {0,-10000},
        {2225,-9749}, {4339,-9010}, {6235,-7818}, {7818,-6235}, {9010,-4339}, {9749,-2225} };
    for (int i = 0; i < 28; ++i) {
        hudterm::Point p;
        const int dx = r * k[i][0], dy = r * k[i][1];
        p.x = (int16_t)(cx + (dx >= 0 ? (dx + 5000) / 10000 : -((-dx + 5000) / 10000)));
        p.y = (int16_t)(cy + (dy >= 0 ? (dy + 5000) / 10000 : -((-dy + 5000) / 10000)));
        if (it.poly.pts.empty() || p.x != it.poly.pts.back().x || p.y != it.poly.pts.back().y) it.poly.pts.push_back(p);
    }
    pic.push_back(it);
}

inline void limitRect(int x0, int y0, int x1, int y1, uint8_t colour, hudterm::Picture& pic) {
    hudterm::Item it;
    it.colour = colour;
    it.width = hudterm::kNoWidth;
    it.poly.type = hudterm::kPolygon;
    hudterm::Point p;
    p.x = (int16_t)x0; p.y = (int16_t)y0; it.poly.pts.push_back(p);
    p.x = (int16_t)x1; it.poly.pts.push_back(p);
    p.y = (int16_t)y1; it.poly.pts.push_back(p);
    p.x = (int16_t)x0; it.poly.pts.push_back(p);
    pic.push_back(it);
}

// The speed-camera picture, drawn on a 46-unit grid around the box's centre and scaled to it: the camera housing seen
// from the side, its lens to the left (towards the car) with a ring and a pupil, the flash on top, on a post with a foot.
inline void cameraIcon(int cx, int cy, int d, uint8_t colour, hudterm::Picture& pic) {
#define S(v) ((v) * d / 46)
    limitRect(cx + S(-6), cy + S(-17), cx + S(6), cy + S(-13), colour, pic);         // flash on top
    limitRect(cx + S(-10), cy + S(-13), cx + S(19), cy + S(7), colour, pic);         // housing
    limitDisc(cx + S(-12), cy + S(-3), S(11), colour, pic);                           // lens hood
    limitDisc(cx + S(-12), cy + S(-3), S(7), hudterm::kCut, pic);                     // lens ring (black = nothing)
    limitDisc(cx + S(-12), cy + S(-3), S(4), colour, pic);                            // lens
    limitRect(cx + S(12), cy + S(-10), cx + S(16), cy + S(-7), hudterm::kCut, pic);   // a window in the housing
    limitRect(cx + S(3), cy + S(7), cx + S(8), cy + S(19), colour, pic);             // post
    limitRect(cx + S(-5), cy + S(19), cx + S(16), cy + S(22), colour, pic);          // foot
#undef S
}

// The sign for kmh, centred in box, appended to pic. False (nothing added) when not due or the box is too small.
inline bool addLimitSign(int kmh, const hudterm::Rect& box, hudterm::Picture& pic) {
    if (!limitSignDue(kmh)) return false;
    const int w = box.x1 - box.x0 + 1, h = box.y1 - box.y0 + 1;
    const int d = w < h ? w : h;
    if (d < 24) return false;
    if (kmh == kCameraIcon) {
        cameraIcon(box.x0 + w / 2, box.y0 + h / 2, d, signColour(), pic);
        return true;
    }
    const int r = d / 2 - 1;                         // 46 px box: radius 22
    const int ring = r / 5 > 3 ? r / 5 : 3;          // 4 px at radius 22
    const int cx = box.x0 + w / 2, cy = box.y0 + h / 2;
    const uint8_t colour = signColour();
    const uint8_t ink = (uint8_t)limitEnvInt("HUD264_LIMIT_INK", colour);
    limitDisc(cx, cy, r, colour, pic);
    limitDisc(cx, cy, r - ring, hudterm::kCut, pic);
    const int inner = 2 * (r - ring);                // 36 px: 2 digits 18 px tall, 3 digits 14 px
    int dh = kmh >= 100 ? inner * 2 / 5 : inner / 2;
    if (dh < 8) dh = 8;
    hudterm::Shape digits;
    hudterm::digits::drawNumber(kmh, cx, cy - dh / 2, dh, digits);
    for (size_t i = 0; i < digits.size(); ++i) {
        hudterm::Item it;
        it.colour = ink;
        it.width = hudterm::kNoWidth;
        it.poly = digits[i];
        pic.push_back(it);
    }
    return true;
}

}  // namespace kombinav
}  // namespace nbt

#endif
