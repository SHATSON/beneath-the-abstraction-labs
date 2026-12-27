/* ls.c - list directories */
#include "lib/ulib.h"

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "/";
    char name[32];
    int i = 0;
    for (; ; i++) {
        int64_t size = readdir(dir, i, name);
        if (size < 0) { if (i == 0 && size != -2) printf("ls: %s: error %ld\n", dir, size); break; }
        if (name[strlen(name) - 1] == '/') printf("  %-16s\n", name);
        else printf("  %-16s %8ld\n", name, size);
    }
    return i ? 0 : 1;
}
