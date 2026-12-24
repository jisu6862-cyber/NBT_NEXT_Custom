// cam_panel.hpp - the camera's screen on the HUD (hud264, user 2026-12-23)
//   a camera ahead:     top line = the camera's kind, the limit sign in the middle, the metres below
//   inside a section:   top line = "average speed 104km/h" (Hangul) once there is an average, the sign, the metres left below
// All text is the cluster's own (street, distance, unit fields): its font, size and place, the same as in the route guidance. Only the
// sign is drawn by us, its middle where BMW's own near view has it: 60,35 (hud_bmw.hpp).
// Seen on the car 2026-12-23 (photo 18:57, camera 19:10): all text stands left of the picture. The distance field is about three Hangul
// wide, its number ends at the unit field, which shows three letters ("km/h" became "km/"). The street field starts at the same left
// edge and showed "average speed 104km/h" whole. So the average can only stand in the top line.
// Of the picture x 19..102, y 0..70 shows (frame seen by camera 19:10): a sign of 60 fills it and stays clear of the text (user: bigger).
// Settings (panel.env beside the cameras, KEY=VALUE lines):
//   HUD264_PANEL_SIGN=60    the sign's box (24..64)
//   HUD264_PANEL_DY=N       the sign N pixels lower (or higher, below 0)
#ifndef HUD264_CAM_PANEL_HPP
#define HUD264_CAM_PANEL_HPP

#include <stdlib.h>
#include <stdio.h>
#include <string>
#include "limit_sign.hpp"

namespace nbt {
namespace kombinav {

extern volatile int g_hud264EndNow;   // 1 = what is on the HUD is a camera and it is over: cleared at once, not after the guidance's 8 s
extern volatile int g_hud264Avg;   // -1 = no section; 0 = in a section, no average yet; the average in km/h. Set by hud264_main.cpp

// The top line inside a section, in UTF-8; "" = the camera's kind as before (no average yet, or no section).
inline std::string panelStreet(int avg) {
    if (avg <= 0) return std::string();
    char b[48];
    snprintf(b, sizeof(b), "평균속도 %dkm/h", avg);
    return b;
}

inline bool panelPicture(int limit, hudterm::Picture& pic) {
    int size = limitEnvInt("HUD264_PANEL_SIGN", 60);
    size = size < 24 ? 24 : size > 64 ? 64 : size;
    const int x = 60 - size / 2, y = 35 - size / 2 + limitEnvInt("HUD264_PANEL_DY", 0);
    const hudterm::Rect box = { (int16_t)x, (int16_t)y, (int16_t)(x + size - 1), (int16_t)(y + size - 1) };
    return addLimitSign(limit, box, pic);
}

}  // namespace kombinav
}  // namespace nbt

#endif
