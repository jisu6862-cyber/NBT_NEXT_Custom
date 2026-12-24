/* mosttest: open the MOST link, then send the HUD messages given as "fkt,hex" (dst 0101, FBlock 82, inst 00, op 6,
   tx 0, var 1/0 - the same frame hud-text.sh uses), back to back, and exit. */
#include "qnx.h"
#include "most.h"
static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
int main(int argc, char **argv)
{
    int i, w;
    struct timespec t0, t1;
    most_verbose = 2;
    if (!most_open("NBTPROJ_HUDX")) { printf("open failed\n"); return 2; }
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (w = 0; w < 100 && !most_up(); ++w) usleep(50000);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("link %s after %ld ms, device 0x%04X\n", most_up() ? "UP" : "NOT up",
           (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000), most_device());
    if (!most_up()) return 3;
    for (i = 1; i < argc; ++i) {
        unsigned char d[300]; unsigned n = 0, fkt = (unsigned)strtoul(argv[i], 0, 16);
        const char *h = argv[i];
        while (*h && *h != ',') ++h;
        if (*h == ',') ++h;
        while (h[0] && h[1] && n < sizeof d) { d[n++] = (unsigned char)(hexval(h[0]) << 4 | hexval(h[1])); h += 2; }
        most_send(0x0101, 0x82, 0x00, fkt, 6, 0, 1, 0, d, n);
    }
    clock_gettime(CLOCK_MONOTONIC, &t0);
    printf("sent %d message(s) in %ld ms\n", argc - 1, (long)((t0.tv_sec - t1.tv_sec) * 1000 + (t0.tv_nsec - t1.tv_nsec) / 1000000));
    usleep(300000);   /* let the connection thread flush before exit */
    return 0;
}