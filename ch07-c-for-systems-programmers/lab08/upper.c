/* upper.c - copy a file, converting it to upper case. Every resource is released on every
 * path, using the "goto cleanup" pattern that the Linux kernel uses throughout. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "upper.h"

int copy_upper(const char *in_path, const char *out_path)
{
    int rc = -1;
    FILE *in = NULL, *out = NULL;
    char *buf = NULL;

    in = fopen(in_path, "rb");
    if (!in) goto cleanup;
    out = fopen(out_path, "wb");
    if (!out) goto cleanup;
    buf = malloc(BUFSZ);
    if (!buf) goto cleanup;

    size_t n;
    while ((n = fread(buf, 1, BUFSZ, in)) > 0) {
        for (size_t i = 0; i < n; i++) buf[i] = (char)toupper((unsigned char)buf[i]);
        if (fwrite(buf, 1, n, out) != n) goto cleanup;
    }
    if (ferror(in)) goto cleanup;
    rc = 0;

cleanup:                                   /* reverse order of acquisition */
    free(buf);
    if (out && fclose(out) != 0) rc = -1;  /* fclose can fail too: data may not be written */
    if (in) fclose(in);
    return rc;
}
