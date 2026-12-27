/* parse.c - a field parser with a classic off-by-length bug (Lab 3).
 * copy_field() copies up to the next ',' into a 16-byte buffer without checking the length.
 * A hand-written loop, so FORTIFY_SOURCE cannot see the destination size and does not help. */
#include <stdio.h>

static int copy_field(const char *in, char *out) {
    int n = 0;
    while (in[n] && in[n] != ',') { out[n] = in[n]; n++; }
    out[n] = '\0';
    return n;
}

__attribute__((noinline)) static int first_field_len(const char *line) {
    char field[16];
    int n = copy_field(line, field);
    printf("field=\"%s\" (%d bytes)\n", field, n);
    return n;
}

int main(int argc, char **argv) {
    return first_field_len(argc > 1 ? argv[1] : "alice,42") > 0 ? 0 : 1;
}
