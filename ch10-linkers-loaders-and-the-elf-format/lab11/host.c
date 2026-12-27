/* host.c - load every plugins/*.so at run time and chain them together. */
#include <dirent.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include "plugin.h"

void host_log(const char *msg) { printf("  [host log] %s\n", msg); }

int main(void)
{
    DIR *d = opendir("plugins");
    struct dirent *e;
    long value = 10;
    while ((e = readdir(d))) {
        if (!strstr(e->d_name, ".so")) continue;
        char path[512];
        snprintf(path, sizeof path, "./plugins/%s", e->d_name);
        void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!h) { printf("skip %s: %s\n", e->d_name, dlerror()); continue; }
        const struct plugin *p = dlsym(h, PLUGIN_ENTRY);
        if (!p) { printf("skip %s: %s\n", e->d_name, dlerror()); dlclose(h); continue; }
        if (p->abi != PLUGIN_ABI) { printf("skip %s: ABI %d, want %d\n", e->d_name, p->abi, PLUGIN_ABI); dlclose(h); continue; }
        long next = p->apply(value);
        printf("%-10s %ld -> %ld\n", p->name, value, next);
        value = next;
        dlclose(h);
    }
    closedir(d);
    printf("result: %ld\n", value);
    return 0;
}
