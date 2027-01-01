// hud_menu.hpp - what iDrive's page "HUD" has set (user 2027-01-01): hud264/menu.cfg beside cameras.bin, lines KEY=VALUE:
//   outline=1  the guidance arrow with its outline, as it always was (default); 0: the arrow alone, filled, without the roads around it
//   colour=1   the camera sign: 1 as it always was (6, yellow), 2 (4, the arrow's own: white by day), 3 (5)
//   sign2=N sign3=N   other palette numbers for 2 and 3, to try on the car. 7 is black on this cluster (hud6wa_profile.hpp)
// Read again while hud264 runs, so a choice shows at once. Without the file nothing is different from before.
#ifndef HUD264_HUD_MENU_HPP
#define HUD264_HUD_MENU_HPP

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace nbt {
struct HudMenu {
    int outline, colour, sign2, sign3, version;                     // version: + 1 with every change
    HudMenu() : outline(1), colour(1), sign2(4), sign3(5), version(0) {}
    // true: something changed
    bool read(const char* path) {
        int o = 1, c = 1, a = 4, b = 5, v;
        FILE* f = fopen(path, "r");
        if (f) {
            char line[64];
            while (fgets(line, sizeof line, f)) {
                if (sscanf(line, "outline=%d", &v) == 1) o = v != 0;
                else if (sscanf(line, "colour=%d", &v) == 1 && v >= 1 && v <= 3) c = v;
                else if (sscanf(line, "sign2=%d", &v) == 1 && v >= 0 && v <= 31) a = v;
                else if (sscanf(line, "sign3=%d", &v) == 1 && v >= 0 && v <= 31) b = v;
            }
            fclose(f);
        }
        if (o == outline && c == colour && a == sign2 && b == sign3) return false;
        outline = o; colour = c; sign2 = a; sign3 = b; ++version;
        return true;
    }
    // the sign's palette number; 0: the program's own (HUD264_LIMIT_COLOUR, else 6)
    int sign() const { return colour == 2 ? sign2 : colour == 3 ? sign3 : 0; }
};
inline HudMenu& hudMenu() { static HudMenu m; return m; }
}  // namespace nbt

#endif