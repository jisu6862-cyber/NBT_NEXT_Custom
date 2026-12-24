// sign_preview.cpp (PC only) - draws limit_sign.hpp's polygons into an SVG of the measured 126 x 77 HUD field, as the
// car would get them: the glyph box 37,23-82,68, colour 6 shown red, black = nothing (the HUD's background).
// usage: sign_preview > out.svg
#include <stdio.h>
#include "limit_sign.hpp"

namespace nbt { namespace kombinav { volatile int g_hud264LimitKmh = 0; } }
using namespace nbt;

static void sign(int kmh, int ox, const char* label) {
    hudterm::Rect canvas = { 0, 0, 125, 76 }, glyph = { 37, 23, 82, 68 };
    hudterm::Picture pic;
    kombinav::addLimitSign(kmh, glyph, pic);
    printf("<g transform='translate(%d,0)'><rect x='0' y='0' width='126' height='77' fill='#000' stroke='#555' stroke-width='0.3'/>\n", ox);
    for (size_t i = 0; i < pic.size(); ++i) {
        const char* c = pic[i].colour == 6 ? "#ffd21f" : pic[i].colour == hudterm::kCut ? "#000" : "#fff";
        printf("<polygon fill='%s' points='", c);
        for (size_t k = 0; k < pic[i].poly.pts.size(); ++k) printf("%d,%d ", pic[i].poly.pts[k].x, pic[i].poly.pts[k].y);
        printf("'/>\n");
    }
    printf("<text x='3' y='74' font-size='6' fill='#fff' font-family='sans-serif'>%s</text></g>\n", label);
    (void)canvas;
}

int main() {
    printf("<svg xmlns='http://www.w3.org/2000/svg' width='1170' height='540' viewBox='0 0 390 80'>\n<rect width='390' height='80' fill='#222'/>\n");
    sign(kombinav::kCameraIcon, 2, "박스형  420 m");
    sign(kombinav::kCameraIcon, 132, "카메라  180 m");
    sign(60, 262, "(old ring sign)");
    printf("</svg>\n");
    return 0;
}
