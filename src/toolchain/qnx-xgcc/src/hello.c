#include "qnx.h"
/* first test program for the NBT: proves start-up, printf, file reading and the clock work */
int main(int argc, char **argv)
{
    char buf[256];
    struct timespec t0, t1;
    int fd, n;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    printf("hello from an open-source GCC build, pid %d, argc %d, argv[0] %s\n", getpid(), argc, argv[0]);
    fd = open("/fs/ram3/nbt-aa-native/nav.state", O_RDONLY);
    if (fd >= 0) {
        n = read(fd, buf, sizeof buf - 1);
        close(fd);
        if (n > 0) { buf[n] = 0; printf("nav.state (%d bytes):\n%s", n, buf); }
    } else printf("nav.state not readable\n");
    usleep(100000);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("slept %ld ms\n", (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000));
    return 0;
}