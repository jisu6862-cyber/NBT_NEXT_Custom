// 12-24: the REGEN caption from real records. docker ... -v <myNBT>:/m qnx65-x86 (see caption line in the commit of 12-24)
#include <cstdio>
#include <cstring>
#include "apps/dpf-status/page/dpf.hpp"
int main() {
    static const char* const word[] = {"(empty)", "NOT NEEDED", "NEEDED", "ACTIVE"};
    struct { const char* soot; const char* bb; const char* on; unsigned want; } t[] = {
        {"199", "0", "0", 1}, {"200", "0", "0", 2}, {"388", "1", "0", 2}, {"199", "6", "0", 1}, {"50", "4", "1", 3},
        {"388", "4", "1", 3}, {"388", "4", "x", 2}, {"x", "0", "0", 0}};
    int bad = 0;
    for (auto& c : t) {
        char r[200];
        snprintf(r, sizeof r, "P1 8 1 %s 120 536 612 600 120 %s 88 x 403 177 0 x 750 %s\nH x x x x x\nR 1 7 0 0\n", c.soot, c.bb, c.on);
        const unsigned got = dpf::regen_caption(dpf::parse(r));
        printf("soot %s, 44BB %s, active %s: %s %s\n", c.soot, c.bb, c.on, word[got], got == c.want ? "ok" : "WRONG");
        bad += got != c.want;
    }
    return bad;
}