/* upper_buggy.c - the same function written with early returns. It works... usually. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include "upper.h"

int copy_upper(const char *in_path, const char *out_path)
{
    FILE *in = fopen(in_path, "rb");
    if (!in) return -1;
    FILE *out = fopen(out_path, "wb");
    if (!out) return -1;                              /* leaks 'in' */
    char *buf = malloc(BUFSZ);
    if (!buf) { fclose(out); return -1; }            /* leaks 'in' */

    size_t n;
    while ((n = fread(buf, 1, BUFSZ, in)) > 0) {
        for (size_t i = 0; i < n; i++) buf[i] = (char)toupper((unsigned char)buf[i]);
        if (fwrite(buf, 1, n, out) != n) { free(buf); return -1; }   /* leaks both files */
    }
    free(buf);
    fclose(out);
    fclose(in);
    return 0;
}
