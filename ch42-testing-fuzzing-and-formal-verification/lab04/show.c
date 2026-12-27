/* show.c - print what each decoder returns for the inputs named on the command line (Lab 4). */
#include <stdio.h>
#include <stdlib.h>
long b64_decode_ref(const char *in, size_t n, unsigned char *out);
long b64_decode_fast(const char *in, size_t n, unsigned char *out);
int main(int argc, char **argv) {
    for (int k = 1; k < argc; k++) {
        FILE *f = fopen(argv[k], "rb"); char buf[4096]; size_t n = fread(buf, 1, sizeof buf, f); fclose(f);
        unsigned char a[4096], b[4096];
        long ra = b64_decode_ref(buf, n, a), rb = b64_decode_fast(buf, n, b);
        printf("%-28.28s %3zu bytes \"", argv[k], n);
        for (size_t i = 0; i < n && i < 24; i++) putchar(buf[i] >= 32 && buf[i] < 127 ? buf[i] : '.');
        printf("\"  ref=%ld fast=%ld\n", ra, rb);
    }
}
