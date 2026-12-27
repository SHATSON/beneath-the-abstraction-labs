/* test.c - check the B+ tree against a reference array through random inserts, overwrites and
 * deletes, with a structural check and a full scan every 10,000 operations.
 * Build: gcc -O2 -Wall [-DSMALL] -o test test.c */
#include "btree.h"
#define R 100000
static uint64_t ref[R]; static char present[R];
static uint64_t rs = 7;
static uint64_t xr(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }
struct cmp { uint64_t next; long bad; };
static void visit(uint64_t k, uint64_t v, void *a) {      /* the scan must yield exactly the present keys */
    struct cmp *c = a; while (c->next < R && !present[c->next]) c->next++;
    if (k != c->next || v != ref[k]) c->bad++;
    c->next = k + 1;
}
int main(int argc, char **argv) {
    long ops = argc > 1 ? atol(argv[1]) : 1000000;
    unlink("test.db"); Tree *t = bt_open("test.db", 64, 0);
    long ins = 0, dels = 0, checks = 0; int maxh = 0;
    for (long i = 1; i <= ops; i++) {
        uint64_t k = xr() % R; int op = xr() % 100;
        int phase = (i / (ops / 4)) % 2;                   /* alternate growing and shrinking phases */
        if (op < (phase ? 30 : 70)) { uint64_t v = xr(); bt_put(t, k, v); ref[k] = v; ins += !present[k]; present[k] = 1; }
        else { int had = bt_del(t, k); if (had != present[k]) { printf("delete(%lu) said %d\n", (unsigned long)k, had); return 1; } dels += had; present[k] = 0; }
        if (i % 10000 == 0) {
            int ld = -1; long nodes = 0, ent = 0;
            long n = bt_check(t, t->m.root, 0, UINT64_MAX, 0, &ld, &nodes, &ent);
            struct cmp c = {0, 0}; long s = bt_scan(t, 0, UINT64_MAX, visit, &c);
            if (n != (long)t->m.count || s != n || c.bad) { printf("mismatch at op %ld: check %ld scan %ld count %lu bad %ld\n", i, n, s, (unsigned long)t->m.count, c.bad); return 1; }
            checks++; if ((int)t->m.height > maxh) maxh = t->m.height;
        }
    }
    for (uint64_t k = 0; k < R; k++) { uint64_t v; int f = bt_get(t, k, &v); if (f != present[k] || (f && v != ref[k])) { printf("get(%lu) wrong\n", (unsigned long)k); return 1; } }
    struct cmp c = {12345, 0}; long s = bt_scan(t, 12345, 23456, visit, &c); long want = 0;
    for (int k = 12345; k <= 23456; k++) want += present[k];
    printf("%ld ops: %ld inserts, %ld deletes, %ld full checks passed, max height %d, final %lu keys, "
           "range [12345, 23456] -> %ld keys (expected %ld)\n", ops, ins, dels, checks, maxh,
           (unsigned long)t->m.count, s, want);
    bt_close(t);
    t = bt_open("test.db", 64, 0);                         /* reopen: everything must still be there */
    long bad = 0; for (uint64_t k = 0; k < R; k++) { uint64_t v; int f = bt_get(t, k, &v); bad += f != present[k] || (f && v != ref[k]); }
    printf("after close and reopen: %ld wrong lookups, file has %u pages, %s\n", bad, t->bp->npages,
           t->m.freelist ? "free list non-empty" : "free list empty");
    bt_close(t); return 0;
}
