/* cachesim.c - a set-associative cache simulator with LRU, FIFO and random replacement,
 * plus the "3C" classification of misses: compulsory (first touch ever), capacity (would
 * miss even in a fully associative LRU cache of the same size) and conflict (the rest). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum policy { LRU, FIFO, RANDOM };

typedef struct {
    int sets, ways, line_bits;
    enum policy pol;
    uint64_t *tag;          /* sets x ways; 0 = empty (we store tag + 1) */
    uint64_t *stamp;        /* LRU: last use time; FIFO: fill time */
    uint64_t now, accesses, misses;
} cache_t;

static cache_t *cache_new(int size, int ways, int line, enum policy pol)
{
    cache_t *c = calloc(1, sizeof *c);
    c->ways = ways;
    c->sets = size / (ways * line);
    c->line_bits = __builtin_ctz(line);
    c->pol = pol;
    c->tag = calloc((size_t)c->sets * ways, sizeof *c->tag);
    c->stamp = calloc((size_t)c->sets * ways, sizeof *c->stamp);
    return c;
}

/* Returns 1 on a hit, 0 on a miss (and fills the line). */
static int cache_access(cache_t *c, uint64_t addr)
{
    uint64_t line = addr >> c->line_bits;
    size_t set = line % (uint64_t)c->sets;
    uint64_t *tg = &c->tag[set * c->ways], *st = &c->stamp[set * c->ways];
    c->now++;
    c->accesses++;
    for (int w = 0; w < c->ways; w++)
        if (tg[w] == line + 1) {
            if (c->pol == LRU) st[w] = c->now;
            return 1;
        }
    c->misses++;
    int victim = 0;
    if (c->pol == RANDOM) victim = rand() % c->ways;
    for (int w = 0; w < c->ways; w++) {
        if (tg[w] == 0) { victim = w; break; }                    /* empty way first */
        if (c->pol != RANDOM && st[w] < st[victim]) victim = w;  /* oldest */
    }
    tg[victim] = line + 1;
    st[victim] = c->now;
    return 0;
}

/* ---------- 3C classification ---------- */
typedef struct {
    cache_t *real, *full;   /* the cache under study, and a fully associative LRU twin */
    uint8_t *seen;          /* has this line ever been touched? (bitmap over 64 MiB) */
    uint64_t compulsory, capacity, conflict;
} three_c_t;

static three_c_t *tc_new(int size, int ways, int line)
{
    three_c_t *t = calloc(1, sizeof *t);
    t->real = cache_new(size, ways, line, LRU);
    t->full = cache_new(size, size / line, line, LRU);       /* one set, all ways */
    t->seen = calloc(1 << 20, 1);
    return t;
}
static void tc_access(three_c_t *t, uint64_t addr)
{
    uint64_t line = addr >> 6;
    int hit = cache_access(t->real, addr), full_hit = cache_access(t->full, addr);
    if (hit) return;
    if (!(t->seen[line >> 3] & (1 << (line & 7)))) t->compulsory++;
    else if (!full_hit) t->capacity++;
    else t->conflict++;
    t->seen[line >> 3] |= (uint8_t)(1 << (line & 7));
}
static void tc_report(const char *name, three_c_t *t)
{
    printf("%-34s %9llu %8.2f%% %10llu %9llu %9llu\n", name,
           (unsigned long long)t->real->accesses, 100.0 * t->real->misses / t->real->accesses,
           (unsigned long long)t->compulsory, (unsigned long long)t->capacity,
           (unsigned long long)t->conflict);
}

/* ---------- access patterns ---------- */
#define L1 48 * 1024, 12, 64                       /* the test machine's L1 data cache */

static void matrix_sum(three_c_t *t, int n, int row_pitch, int column_major)
{
    for (int rep = 0; rep < 2; rep++)               /* twice: second pass shows reuse */
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                int r = column_major ? j : i, c = column_major ? i : j;
                tc_access(t, ((uint64_t)r * row_pitch + c) * 8);   /* doubles */
            }
}

int main(void)
{
    /* 1. Validate against Lab 4: N lines 4096 bytes apart, visited round robin. */
    printf("Lab 4 pattern (N lines, 4096 B apart, 1000 rounds), simulated L1 miss rate:\n");
    printf("%6s %8s %8s %8s\n", "lines", "LRU", "FIFO", "random");
    for (int n = 10; n <= 14; n++) {
        printf("%6d", n);
        for (int pol = LRU; pol <= RANDOM; pol++) {
            cache_t *c = cache_new(L1, (enum policy)pol);
            for (int r = 0; r < 1000; r++)
                for (int i = 0; i < n; i++) cache_access(c, (uint64_t)i * 4096);
            printf(" %7.1f%%", 100.0 * c->misses / c->accesses);
        }
        printf("\n");
    }

    /* 2. The 3Cs for summing an n x n matrix of doubles in the 48 KiB L1. */
    printf("\n%-34s %9s %9s %10s %9s %9s\n", "pattern (L1, 48 KiB, 12-way, LRU)",
           "accesses", "miss rate", "compulsory", "capacity", "conflict");
    struct { const char *name; int n, pitch, colmajor; } p[] = {
        { "64x64, row order",              64,  64, 0 },
        { "64x64, column order",           64,  64, 1 },
        { "512x512, row order",           512, 512, 0 },
        { "512x512, column order",        512, 512, 1 },
        { "512x512 padded to 520, column", 512, 520, 1 },
    };
    for (unsigned k = 0; k < sizeof p / sizeof p[0]; k++) {
        three_c_t *t = tc_new(L1);
        matrix_sum(t, p[k].n, p[k].pitch, p[k].colmajor);
        tc_report(p[k].name, t);
    }
    return 0;
}
