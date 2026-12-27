/* cat.c - copy files to standard output */
#include "lib/ulib.h"

int main(int argc, char **argv)
{
    char buf[512];
    for (int i = 1; i < argc; i++) {
        int fd = open(argv[i], O_RDONLY);
        if (fd < 0) { printf("cat: %s: error %d\n", argv[i], fd); return 1; }
        int64_t n;
        while ((n = read(fd, buf, sizeof buf)) > 0) write(1, buf, n);
        close(fd);
    }
    return 0;
}
