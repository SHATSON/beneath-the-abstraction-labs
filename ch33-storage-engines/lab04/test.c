/* test.c - exercise the slotted page: fill it, fragment it, compact it, then check it against a
 * simple model through 200,000 random operations.
 * Build: gcc -O2 -Wall -o test test.c */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "slotted.h"

static void show(uint8_t *p, const char *when) {
    Header *h = HDR(p); int live = 0, bytes = 0;
    for (int i = 0; i < h->nslots; i++) if (SLOT(p, i)->len) { live++; bytes += SLOT(p, i)->len; }
    printf("%-34s slots %3d (live %3d)  record bytes %4d  contiguous free %4d  garbage %4d\n",
           when, h->nslots, live, bytes, sp_free(p), h->garbage);
}

int main(void) {
    static uint8_t p[PAGE]; char rec[300]; sp_init(p); srand(1);
    int n = 0;
    for (;; n++) {                                       /* records of 20-120 bytes until the page is full */
        int len = 20 + rand() % 101; memset(rec, 'a' + n % 26, len);
        if (sp_insert(p, rec, len) < 0) break;
    }
    show(p, "after filling");
    for (int i = 0; i < n; i += 2) sp_delete(p, i);       /* delete every other record */
    show(p, "after deleting even slots");
    memset(rec, 'Z', 200);
    printf("insert 200 B -> slot %d\n", sp_insert(p, rec, 200));
    show(p, "after that insert (compacted)");
    const uint8_t *r = NULL; int len = sp_get(p, 1, &r);
    printf("slot 1 still holds %d bytes of '%c' at offset %ld\n", len, r[0], (long)(r - p));

    /* random operations against a model: slot -> (length, fill byte) */
    sp_init(p); static int mlen[PAGE], mch[PAGE]; long ops = 0, full = 0, compactions = 0;
    for (int i = 0; i < 200000; i++, ops++) {
        int op = rand() % 3, nslots = HDR(p)->nslots;
        if (op == 0 || nslots == 0) {
            int l = 1 + rand() % 250, c = 'a' + rand() % 26; memset(rec, c, l);
            uint16_t before = HDR(p)->free_hi;
            int s = sp_insert(p, rec, l);
            if (s < 0) { full++; continue; }
            compactions += HDR(p)->free_hi + l > before;      /* data region moved up: compaction ran */
            mlen[s] = l; mch[s] = c;
        } else {
            int s = rand() % nslots; if (!SLOT(p, s)->len) continue;
            if (op == 1) { sp_delete(p, s); mlen[s] = 0; }
            else {
                int l = 1 + rand() % 250, c = 'a' + rand() % 26; memset(rec, c, l);
                if (sp_update(p, s, rec, l) >= 0) { mlen[s] = l; mch[s] = c; } else full++;
            }
        }
        for (int s = 0; s < HDR(p)->nslots; s++) {          /* every live slot matches the model */
            int l = sp_get(p, s, &r);
            assert((l < 0 ? 0 : l) == mlen[s]);
            for (int k = 0; k < l; k++) assert(r[k] == mch[s]);
        }
    }
    printf("random test: %ld operations, %ld refused for lack of space, %ld compactions, all reads matched\n",
           ops, full, compactions);
    show(p, "final state");
    return 0;
}
