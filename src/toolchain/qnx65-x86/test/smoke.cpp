// smoke.cpp - first check of the C++ build on the car: static constructor, std::string/vector/sort, printf, a thread
// with a mutex and condition variable, clock_gettime, stat (st_mode offset), errno, getenv.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
#include <sys/stat.h>
#include <string>
#include <vector>
#include <algorithm>

static int g_ctor = 0;
struct Ctor { Ctor() { g_ctor = 42; } } g_c;

static pthread_mutex_t mu;
static pthread_cond_t cv;
static int done = 0;

static void* worker(void* arg) {
    std::string* s = (std::string*)arg;
    pthread_mutex_lock(&mu);
    *s += " + thread";
    done = 1;
    pthread_cond_signal(&cv);
    pthread_mutex_unlock(&mu);
    return NULL;
}

int main(int argc, char** argv) {
    printf("smoke: static ctor %s\n", g_ctor == 42 ? "ok" : "MISSING");
    std::vector<std::string> v;
    v.push_back("zeta"); v.push_back("alpha"); v.push_back("mid");
    std::sort(v.begin(), v.end());
    std::string all;
    for (size_t i = 0; i < v.size(); ++i) all += v[i] + (i + 1 < v.size() ? "," : "");
    printf("smoke: sorted %s (%s)\n", all.c_str(), all == "alpha,mid,zeta" ? "ok" : "WRONG");
    char buf[32];
    snprintf(buf, sizeof buf, "%lld/%.2f", 1234567890123LL, 3.14159);
    printf("smoke: snprintf %s\n", buf);

    pthread_mutex_init(&mu, NULL);
    pthread_cond_init(&cv, NULL);
    std::string msg = "main";
    pthread_t t;
    int rc = pthread_create(&t, NULL, worker, &msg);
    pthread_mutex_lock(&mu);
    while (!done) pthread_cond_wait(&cv, &mu);
    pthread_mutex_unlock(&mu);
    pthread_join(t, NULL);
    printf("smoke: thread rc=%d %s\n", rc, msg.c_str());

    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    printf("smoke: monotonic %ld.%03ld s\n", (long)ts.tv_sec, ts.tv_nsec / 1000000);

    const char* path = argc > 1 ? argv[1] : "/bin/sh";
    struct stat st;
    memset(&st, 0, sizeof st);
    int sr = stat(path, &st);
    printf("smoke: stat(%s)=%d mode=%o size=%ld reg=%d\n", path, sr, st.st_mode, (long)st.st_size, S_ISREG(st.st_mode));
    const unsigned char* b = (const unsigned char*)&st;
    printf("smoke: stat bytes:");
    for (int i = 0; i < 72; ++i) printf("%s%02x", i % 4 ? "" : " ", b[i]);
    printf("\n");

    errno = 0;
    FILE* f = fopen("/nonexistent/x", "r");
    printf("smoke: fopen missing -> %p errno=%d (%s)\n", (void*)f, errno, strerror(errno));
    printf("smoke: strerror(260)=%s strerror(236)=%s\n", strerror(260), strerror(236));
    printf("smoke: HOME=%s\n", getenv("HOME") ? getenv("HOME") : "(unset)");
    fflush(stdout);
    return 0;
}
