/* wc.c - count lines, words and bytes */
#include "lib/ulib.h"

int main(int argc, char **argv)
{
    char buf[512];
    for (int i = 1; i < argc; i++) {
        int fd = open(argv[i], O_RDONLY);
        if (fd < 0) { printf("wc: %s: error %d\n", argv[i], fd); return 1; }
        int64_t n, lines = 0, words = 0, bytes = 0, inword = 0;
        while ((n = read(fd, buf, sizeof buf)) > 0)
            for (int j = 0; j < n; j++) {
                bytes++;
                if (buf[j] == '\n') lines++;
                if (buf[j] == ' ' || buf[j] == '\n' || buf[j] == '\t') inword = 0;
                else if (!inword) { inword = 1; words++; }
            }
        printf("%7ld %7ld %7ld %s\n", lines, words, bytes, argv[i]);
        close(fd);
    }
    return 0;
}
