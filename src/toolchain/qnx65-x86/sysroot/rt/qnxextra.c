/* popen / pclose: the car's libc.so has none. Same steps as the copy qcc links into native_service: the shell found in
   confstr(_CS_PATH) (else /bin/sh), started with spawn() and only descriptors 0-2 (fork() fails in a program with
   threads), the exit status from waitpid(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <pthread.h>
#include <sys/wait.h>
extern int spawn(const char *, int, const int *, const void *, char *const *, char *const *);
struct child { struct child *next; FILE *f; int pid; };
static struct child *g_children;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

static const char *shell(char *buf, size_t n)
{
    char dirs[1025];
    const size_t k = confstr(_CS_PATH, dirs, sizeof(dirs));
    char *p = dirs;
    if (k && k <= sizeof(dirs))
        while (p && *p) {
            char *e = strchr(p, ':');
            if (e) *e++ = 0;
            snprintf(buf, n, "%s/sh", p);
            if (*p && access(buf, X_OK) == 0) return buf;
            p = e;
        }
    return "/bin/sh";
}

FILE *popen(const char *command, const char *mode)
{
    char path[1100], *argv[4];
    int fd[2], map[3], rd;
    struct child *c;
    if (!mode || (*mode != 'r' && *mode != 'w')) { errno = EINVAL; return 0; }
    rd = *mode == 'r';
    if (!(c = (struct child *)malloc(sizeof(*c)))) return 0;
    if (pipe(fd)) { free(c); return 0; }
    if (!(c->f = fdopen(fd[rd ? 0 : 1], mode))) { close(fd[0]); close(fd[1]); free(c); return 0; }
    map[0] = rd ? 0 : fd[0]; map[1] = rd ? fd[1] : 1; map[2] = 2;
    argv[0] = (char *)"sh"; argv[1] = (char *)"-c"; argv[2] = (char *)command; argv[3] = 0;
    c->pid = spawn(shell(path, sizeof(path)), 3, map, 0, argv, 0);
    if (c->pid == -1) { const int e = errno; fclose(c->f); close(fd[rd ? 1 : 0]); free(c); errno = e; return 0; }
    close(fd[rd ? 1 : 0]);
    pthread_mutex_lock(&g_lock); c->next = g_children; g_children = c; pthread_mutex_unlock(&g_lock);
    return c->f;
}

int pclose(FILE *f)
{
    struct child **p, *c;
    int status = 0, r, pid;
    pthread_mutex_lock(&g_lock);
    for (p = &g_children; (c = *p) && c->f != f; p = &c->next) ;
    if (c) *p = c->next;
    pthread_mutex_unlock(&g_lock);
    if (!c) { errno = EINVAL; return -1; }
    pid = c->pid;
    fclose(c->f); free(c);
    do r = waitpid(pid, &status, 0); while (r == -1 && errno == EINTR);
    return r == -1 ? -1 : status;
}