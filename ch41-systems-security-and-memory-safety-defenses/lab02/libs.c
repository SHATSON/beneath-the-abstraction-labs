/* libs.c - print where two shared libraries of different sizes were loaded (Lab 2). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <link.h>
int main(void) {
    const char *libs[] = { "libm.so.6", "libz.so.1", "libcrypto.so.3" };
    for (int i = 0; i < 3; i++) {
        void *h = dlopen(libs[i], RTLD_NOW);
        struct link_map *lm; dlinfo(h, RTLD_DI_LINKMAP, &lm);
        printf("%s=0x%lx\n", libs[i], (unsigned long)lm->l_addr);
    }
}
