/* fort.c - three buffer bugs, to see which _FORTIFY_SOURCE level catches which (Lab 4).
 * usage: fort fixed|dynamic|member N   copies N bytes of 'A' into a buffer that is too small. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct rec { char tag[8]; int id; };

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    size_t n = strtoul(argv[2], NULL, 10);
    char *src = malloc(n); memset(src, 'A', n);
    if (strcmp(argv[1], "fixed") == 0) {             /* size known at compile time */
        char buf[16];
        memcpy(buf, src, n);
        printf("fixed: copied %zu into 16\n", n); fflush(stdout);
        return buf[0] == 'A' ? 0 : 1;
    }
    if (strcmp(argv[1], "dynamic") == 0) {           /* size known only at run time */
        size_t cap = n / 2 + 1;
        char *buf = malloc(cap);
        memcpy(buf, src, n);
        printf("dynamic: copied %zu into %zu\n", n, cap); fflush(stdout);
        return buf[0] == 'A' ? 0 : 1;
    }
    if (strcmp(argv[1], "member") == 0) {            /* overflow from one struct member into the next */
        struct rec r = { "", 7 };
        memcpy(r.tag, src, n);
        printf("member: copied %zu into tag[8], id is now %d\n", n, r.id); fflush(stdout);
        return 0;
    }
    return 2;
}
