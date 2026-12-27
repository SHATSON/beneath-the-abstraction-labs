/* burn.c - a CPU-bound program with a recognizable call tree, for profiling:
 * main -> work -> {hash_block, sort_block, touch_pages}
 * Build: gcc -O1 -g -fno-omit-frame-pointer -fno-inline -o burn burn.c     Usage: ./burn SECS */
#include <stdlib.h>
#include <string.h>
#include <time.h>

static unsigned hash_block(const unsigned char *p, size_t n) {
    unsigned h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;   /* FNV-1a */
    return h;
}
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static void sort_block(int *v, size_t n) {
    for (size_t i = 0; i < n; i++) v[i] = rand();
    qsort(v, n, sizeof *v, cmp);
}
static void touch_pages(void) {                       /* page faults: kernel time */
    char *p = malloc(8 << 20);
    for (size_t i = 0; i < (8 << 20); i += 4096) p[i] = 1;
    free(p);
}
static unsigned work(unsigned char *buf, int *v) {
    unsigned h = 0;
    for (int r = 0; r < 6; r++) h ^= hash_block(buf, 1 << 20);
    for (int r = 0; r < 3; r++) sort_block(v, 1 << 15);
    touch_pages();
    return h;
}
int main(int argc, char **argv) {
    int secs = argc > 1 ? atoi(argv[1]) : 10;
    unsigned char *buf = malloc(1 << 20); memset(buf, 7, 1 << 20);
    int *v = malloc(sizeof(int) << 15);
    volatile unsigned sink = 0;
    time_t end = time(NULL) + secs;
    while (time(NULL) < end) sink ^= work(buf, v);
    return 0;
}
