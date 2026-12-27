/* btree.h - a disk-based B+ tree of 64-bit keys and values on top of Lab 5's buffer pool.
 * Page 0 holds the metadata; every other page is a node.
 *   leaf:     [leaf=1 | n | next leaf] keys[LCAP] values[LCAP]
 *   interior: [leaf=0 | n | unused   ] keys[ICAP] children[ICAP+1]
 * In an interior node, keys[i] is the smallest key reachable through children[i+1].
 * Deletion merges a node with a sibling when it falls below half full and the two fit in one
 * page; it never redistributes. Freed pages go on a free list in the metadata page. */
#include "../lab05/bufpool.h"

#ifdef SMALL                     /* tiny nodes, so that tests split and merge constantly */
#define LCAP 4
#define ICAP 4
#else
#define LCAP 255                 /* (4096 - 8) / 16 */
#define ICAP 340                 /* (4096 - 8 - 4) / 12 */
#endif
typedef struct { uint16_t leaf, n; uint32_t next; } NH;
typedef struct { uint32_t root, height, freelist, rightmost_split; uint64_t count; } Meta;
#define H(p) ((NH *)(p))
#define K(p) ((uint64_t *)((p) + 8))
#define V(p) (K(p) + LCAP)
#define C(p) ((uint32_t *)(K(p) + ICAP))
typedef struct { Pool *bp; Meta m; } Tree;

static uint32_t node_alloc(Tree *t) {
    uint32_t pg;
    if (t->m.freelist) { pg = t->m.freelist; uint8_t *p = bp_fetch(t->bp, pg); t->m.freelist = H(p)->next; bp_unpin(t->bp, pg, 0); }
    else pg = bp_alloc(t->bp);
    return pg;
}
static void node_free(Tree *t, uint32_t pg) {
    uint8_t *p = bp_fetch(t->bp, pg); memset(p, 0, PAGE); H(p)->next = t->m.freelist; bp_unpin(t->bp, pg, 1);
    t->m.freelist = pg;
}

static Tree *bt_open(const char *path, int frames, int rightmost_split) {
    Tree *t = calloc(1, sizeof *t); t->bp = bp_open(path, frames, CLOCK);
    if (t->bp->npages == 0) {                                  /* new file: meta page + an empty root leaf */
        bp_alloc(t->bp); t->m = (Meta){node_alloc(t), 1, 0, rightmost_split, 0};
        uint8_t *r = bp_fetch(t->bp, t->m.root); H(r)->leaf = 1; bp_unpin(t->bp, t->m.root, 1);
    } else { uint8_t *m = bp_fetch(t->bp, 0); memcpy(&t->m, m, sizeof t->m); bp_unpin(t->bp, 0, 0); }
    return t;
}
static void bt_close(Tree *t) {
    uint8_t *m = bp_fetch(t->bp, 0); memcpy(m, &t->m, sizeof t->m); bp_unpin(t->bp, 0, 1);
    bp_close(t->bp); free(t);
}

static int lower(const uint64_t *k, int n, uint64_t x) { int lo = 0, hi = n; while (lo < hi) { int m = (lo + hi) / 2; if (k[m] < x) lo = m + 1; else hi = m; } return lo; }
static int upper(const uint64_t *k, int n, uint64_t x) { int lo = 0, hi = n; while (lo < hi) { int m = (lo + hi) / 2; if (k[m] <= x) lo = m + 1; else hi = m; } return lo; }

static int bt_get(Tree *t, uint64_t key, uint64_t *val) {
    uint32_t pg = t->m.root;
    for (;;) {
        uint8_t *p = bp_fetch(t->bp, pg);
        if (H(p)->leaf) {
            int i = lower(K(p), H(p)->n, key), found = i < H(p)->n && K(p)[i] == key;
            if (found) *val = V(p)[i];
            bp_unpin(t->bp, pg, 0); return found;
        }
        uint32_t child = C(p)[upper(K(p), H(p)->n, key)]; bp_unpin(t->bp, pg, 0); pg = child;
    }
}

/* insert below pg; on a split, returns 1 with the new right node and its separator key */
static int ins(Tree *t, uint32_t pg, uint64_t key, uint64_t val, uint64_t *upkey, uint32_t *right) {
    uint8_t *p = bp_fetch(t->bp, pg); int n = H(p)->n;
    if (H(p)->leaf) {
        int i = lower(K(p), n, key);
        if (i < n && K(p)[i] == key) { V(p)[i] = val; bp_unpin(t->bp, pg, 1); return 0; }   /* overwrite */
        t->m.count++;
        if (n < LCAP) {
            memmove(K(p) + i + 1, K(p) + i, (n - i) * 8); memmove(V(p) + i + 1, V(p) + i, (n - i) * 8);
            K(p)[i] = key; V(p)[i] = val; H(p)->n++; bp_unpin(t->bp, pg, 1); return 0;
        }
        uint64_t tk[LCAP + 1], tv[LCAP + 1];                     /* full: split into two leaves */
        memcpy(tk, K(p), i * 8); memcpy(tv, V(p), i * 8); tk[i] = key; tv[i] = val;
        memcpy(tk + i + 1, K(p) + i, (n - i) * 8); memcpy(tv + i + 1, V(p) + i, (n - i) * 8);
        int keep = (t->m.rightmost_split && i == n && H(p)->next == 0) ? LCAP : (LCAP + 1) / 2;
        uint32_t rp = node_alloc(t); uint8_t *r = bp_fetch(t->bp, rp);
        H(r)->leaf = 1; H(r)->n = LCAP + 1 - keep; H(r)->next = H(p)->next;
        memcpy(K(r), tk + keep, H(r)->n * 8); memcpy(V(r), tv + keep, H(r)->n * 8);
        H(p)->n = keep; H(p)->next = rp; memcpy(K(p), tk, keep * 8); memcpy(V(p), tv, keep * 8);
        *upkey = K(r)[0]; *right = rp;
        bp_unpin(t->bp, rp, 1); bp_unpin(t->bp, pg, 1); return 1;
    }
    int i = upper(K(p), n, key); uint64_t ck; uint32_t cr;
    if (!ins(t, C(p)[i], key, val, &ck, &cr)) { bp_unpin(t->bp, pg, 0); return 0; }
    if (n < ICAP) {                                             /* room for the child's separator */
        memmove(K(p) + i + 1, K(p) + i, (n - i) * 8); memmove(C(p) + i + 2, C(p) + i + 1, (n - i) * 4);
        K(p)[i] = ck; C(p)[i + 1] = cr; H(p)->n++; bp_unpin(t->bp, pg, 1); return 0;
    }
    uint64_t tk[ICAP + 1]; uint32_t tc[ICAP + 2];               /* full: split; the middle key moves up */
    memcpy(tk, K(p), i * 8); tk[i] = ck; memcpy(tk + i + 1, K(p) + i, (n - i) * 8);
    memcpy(tc, C(p), (i + 1) * 4); tc[i + 1] = cr; memcpy(tc + i + 2, C(p) + i + 1, (n - i) * 4);
    int mid = (t->m.rightmost_split && i == n) ? ICAP - 1 : (ICAP + 1) / 2;   /* appending: left stays full */
    uint32_t rp = node_alloc(t); uint8_t *r = bp_fetch(t->bp, rp);
    H(r)->leaf = 0; H(r)->n = ICAP - mid;
    memcpy(K(r), tk + mid + 1, H(r)->n * 8); memcpy(C(r), tc + mid + 1, (H(r)->n + 1) * 4);
    H(p)->n = mid; memcpy(K(p), tk, mid * 8); memcpy(C(p), tc, (mid + 1) * 4);
    *upkey = tk[mid]; *right = rp;
    bp_unpin(t->bp, rp, 1); bp_unpin(t->bp, pg, 1); return 1;
}

static void bt_put(Tree *t, uint64_t key, uint64_t val) {
    uint64_t k; uint32_t r;
    if (!ins(t, t->m.root, key, val, &k, &r)) return;
    uint32_t nr = node_alloc(t); uint8_t *p = bp_fetch(t->bp, nr);   /* the root split: grow a level */
    H(p)->leaf = 0; H(p)->n = 1; K(p)[0] = k; C(p)[0] = t->m.root; C(p)[1] = r;
    bp_unpin(t->bp, nr, 1); t->m.root = nr; t->m.height++;
}

/* merge child j+1 of parent p into child j, if they fit; returns 1 if merged */
static int merge(Tree *t, uint8_t *p, int j) {
    uint32_t lp = C(p)[j], rp = C(p)[j + 1];
    uint8_t *l = bp_fetch(t->bp, lp), *r = bp_fetch(t->bp, rp); int ln = H(l)->n, rn = H(r)->n, ok;
    if (H(l)->leaf) {
        if ((ok = ln + rn <= LCAP)) {
            memcpy(K(l) + ln, K(r), rn * 8); memcpy(V(l) + ln, V(r), rn * 8); H(l)->n += rn; H(l)->next = H(r)->next;
        }
    } else if ((ok = ln + 1 + rn <= ICAP)) {                    /* the separator comes down between them */
        K(l)[ln] = K(p)[j]; memcpy(K(l) + ln + 1, K(r), rn * 8); memcpy(C(l) + ln + 1, C(r), (rn + 1) * 4);
        H(l)->n += 1 + rn;
    }
    bp_unpin(t->bp, rp, 0); bp_unpin(t->bp, lp, ok);
    if (!ok) return 0;
    int n = H(p)->n;                                            /* drop separator j and child j+1 */
    memmove(K(p) + j, K(p) + j + 1, (n - j - 1) * 8); memmove(C(p) + j + 1, C(p) + j + 2, (n - j - 1) * 4);
    H(p)->n--; node_free(t, rp); return 1;
}

static int del(Tree *t, uint32_t pg, uint64_t key) {             /* returns 1 if the key was there */
    uint8_t *p = bp_fetch(t->bp, pg); int n = H(p)->n, found;
    if (H(p)->leaf) {
        int i = lower(K(p), n, key);
        if ((found = i < n && K(p)[i] == key)) {
            memmove(K(p) + i, K(p) + i + 1, (n - i - 1) * 8); memmove(V(p) + i, V(p) + i + 1, (n - i - 1) * 8); H(p)->n--;
        }
        bp_unpin(t->bp, pg, found); return found;
    }
    int i = upper(K(p), n, key);
    if (!(found = del(t, C(p)[i], key))) { bp_unpin(t->bp, pg, 0); return 0; }
    uint8_t *c = bp_fetch(t->bp, C(p)[i]); int under = H(c)->n < (H(c)->leaf ? LCAP : ICAP) / 2; bp_unpin(t->bp, C(p)[i], 0);
    if (under && !(i > 0 && merge(t, p, i - 1)) && i < H(p)->n) merge(t, p, i);   /* left sibling, else right */
    bp_unpin(t->bp, pg, 1); return 1;
}

static inline int bt_del(Tree *t, uint64_t key) {
    if (!del(t, t->m.root, key)) return 0;
    t->m.count--;
    uint8_t *r = bp_fetch(t->bp, t->m.root);
    if (!H(r)->leaf && H(r)->n == 0) {                          /* the root has one child left: shrink */
        uint32_t old = t->m.root; t->m.root = C(r)[0]; t->m.height--; bp_unpin(t->bp, old, 0); node_free(t, old);
    } else bp_unpin(t->bp, t->m.root, 0);
    return 1;
}

/* visit keys in [lo, hi] in order via the leaf chain; returns how many */
static long bt_scan(Tree *t, uint64_t lo, uint64_t hi, void (*fn)(uint64_t, uint64_t, void *), void *arg) {
    uint32_t pg = t->m.root; long cnt = 0;
    for (;;) {
        uint8_t *p = bp_fetch(t->bp, pg);
        if (H(p)->leaf) { bp_unpin(t->bp, pg, 0); break; }
        uint32_t c = C(p)[upper(K(p), H(p)->n, lo)]; bp_unpin(t->bp, pg, 0); pg = c;
    }
    while (pg) {
        uint8_t *p = bp_fetch(t->bp, pg); int i = lower(K(p), H(p)->n, lo); uint32_t next = H(p)->next;
        for (; i < H(p)->n; i++) {
            if (K(p)[i] > hi) { bp_unpin(t->bp, pg, 0); return cnt; }
            if (fn) fn(K(p)[i], V(p)[i], arg);
            cnt++;
        }
        bp_unpin(t->bp, pg, 0); pg = next;
    }
    return cnt;
}

/* structural check: sorted keys inside separator bounds, all leaves at one depth; returns keys */
static long bt_check(Tree *t, uint32_t pg, uint64_t lo, uint64_t hi, int depth, int *leafdepth, long *nodes, long *entries) {
    uint8_t *p = bp_fetch(t->bp, pg); int n = H(p)->n; long cnt = 0; (*nodes)++; *entries += n;
    for (int i = 0; i < n; i++) {
        if (K(p)[i] < lo || K(p)[i] >= hi || (i && K(p)[i - 1] >= K(p)[i])) { fprintf(stderr, "bad key order at page %u\n", pg); exit(1); }
    }
    if (H(p)->leaf) {
        if (*leafdepth < 0) *leafdepth = depth;
        else if (*leafdepth != depth) { fprintf(stderr, "leaves at different depths\n"); exit(1); }
        cnt = n;
    } else for (int i = 0; i <= n; i++)
        cnt += bt_check(t, C(p)[i], i ? K(p)[i - 1] : lo, i < n ? K(p)[i] : hi, depth + 1, leafdepth, nodes, entries);
    bp_unpin(t->bp, pg, 0); return cnt;
}
