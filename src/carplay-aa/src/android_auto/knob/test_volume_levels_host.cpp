// Host test: nbt_knob's volume messages (20/00 C08) for "Separate navigation volume" (../../carplay/nav_music.h): both
// levels in nbt-aa-levels, and what our volume popup is told. The payloads are those of the car (traces 2026-11-27,
// 12-10): 01 00 LEVEL LOWEST 64; lowest 00 entertainment, 19 navigation, b8 and the telephone.
//   g++ -std=gnu++0x -Iref nbt_knob's sources as in build_qnx.py, this file in place of nbt_knob.cpp
#define main knob_main
#include "nbt_knob.cpp"
#undef main
#include <sys/stat.h>

static int failed = 0, checks = 0;
static void is(const char* path, const char* want, const char* what) {
    char b[64] = "";
    if (FILE* f = fopen(path, "r")) { if (!fgets(b, sizeof(b), f)) b[0] = 0; fclose(f); }
    b[strcspn(b, "\n")] = 0;
    const bool ok = !strcmp(b, want);
    ++checks; failed += !ok;
    printf("%s  %s: \"%s\"%s%s\n", ok ? "ok  " : "FAIL", what, b, ok ? "" : ", wanted ", ok ? "" : want);
}
static void c08(unsigned level, unsigned lowest) {
    const uint8_t d[5] = {1, 0, (uint8_t)level, (uint8_t)lowest, 0x64};
    nbt::most::View m;
    memset(&m, 0, sizeof(m));
    m.fblock = 0x20; m.fkt = 0xC08; m.op = 0xC; m.data = d; m.len = 5;
    onVolume(m, 0);
}
static void turn() {   // the volume knob, one step to the right
    const uint8_t d[2] = {2, 1};
    nbt::most::View m;
    memset(&m, 0, sizeof(m));
    m.fblock = 0x15; m.inst = 0x0C; m.fkt = 0xC01; m.op = 0xC; m.data = d; m.len = 2;
    onVolKnob(m, 0);
}

int main() {
    const char* const L = "/fs/ram3/nbt-aa-levels";
    const char* const V = "/fs/ram3/nbt-aa-volume";
    mkdir("/fs", 0755); mkdir("/fs/ram3", 0755);
    remove(L); remove(V);
    c08(40, 0);
    is(L, "40 -1", "our source starts at 40");
    is(V, "", "no key: no popup");
    c08(45, 0x19);
    is(L, "40 -1", "the telephone's volume is not navigation's");
    g_promptBuilt = true;            // b8 is up
    c08(30, 0x19);
    is(L, "40 30", "b8 comes up at 30");
    turn(); c08(32, 0x19);
    is(L, "40 32", "the knob during a prompt sets navigation's");
    is(V, "1 32 100 0 281", "the popup shows it as Volume, not as a telephone call");
    c08(40, 0);
    is(V, "1 32 100 0 281", "the entertainment level said again meanwhile: not shown");
    g_bmwMicBusy = true;             // a call during it
    c08(61, 0x19);
    is(L, "40 32", "a call's volume is not navigation's either");
    is(V, "2 61 100 0 2", "and is shown as the telephone's");
    g_bmwMicBusy = false; g_promptBuilt = false; g_telVolAt = -100000;
    turn(); c08(42, 0);
    is(L, "42 32", "after the prompt the knob sets the music's");
    is(V, "3 42 100 0 1", "and is shown as Entertainment");
    c08(0, 0);
    is(L, "0 32", "muted");
    remove(L); remove(V);
    printf("%d checks, %d failed\n", checks, failed);
    return failed != 0;
}
