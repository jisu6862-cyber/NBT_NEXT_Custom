#include <dlfcn.h>
#include <stdio.h>
int main(int, char **v) { void *h = dlopen(v[1], RTLD_NOW); if (!h) { printf("FAIL dlopen %s\n", dlerror()); return 1; }
  int (*f)() = (int (*)())dlsym(h, "plug_test"); int r = f ? f() : -1; printf("%s library: constructor, throw/catch inside (%d)\n", r == 42 ? "ok  " : "FAIL", r); dlclose(h); return r != 42; }
