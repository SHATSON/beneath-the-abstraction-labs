/* bufpool.h - a buffer pool manager: a fixed set of in-memory frames caching 4 KiB pages of one
 * file, with pin counts, dirty bits and three replacement policies:
 *   LRU    evict the frame used least recently
 *   CLOCK  a reference bit per frame and a sweeping hand: an approximation of LRU
 *   LRU2   LRU-K with K = 2: evict the page whose second-most-recent use is oldest; pages used
 *          only once go first. History is kept for every page ever seen (a simplification).
 * Pages are read and written with pread/pwrite; the pool never relies on mmap. */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PAGE 4096
enum { LRU, CLOCK, LRU2 };
typedef struct { uint32_t page; int pin, dirty, ref, valid; } Frame;
typedef struct {
    int fd, nframes, used, policy, hand; uint32_t npages, fpages, cap;   /* pages allocated / pages in the file */
    Frame *f; uint8_t *mem; int32_t *where;          /* where[page] = frame or -1 */
    uint64_t tick, *last, *prev;                      /* per page: last and previous access time */
    uint64_t hits, misses, reads, writes;
} Pool;

static void grow(Pool *bp, uint32_t page) {          /* per-page tables cover page numbers seen so far */
    if (page < bp->cap) return;
    uint32_t c = bp->cap ? bp->cap : 1024; while (c <= page) c *= 2;
    bp->where = realloc(bp->where, c * sizeof *bp->where); bp->last = realloc(bp->last, c * 8); bp->prev = realloc(bp->prev, c * 8);
    for (uint32_t i = bp->cap; i < c; i++) { bp->where[i] = -1; bp->last[i] = bp->prev[i] = 0; }
    bp->cap = c;
}

static Pool *bp_open(const char *path, int nframes, int policy) {
    Pool *bp = calloc(1, sizeof *bp);
    bp->fd = open(path, O_RDWR | O_CREAT, 0644); if (bp->fd < 0) { perror(path); exit(1); }
    bp->npages = bp->fpages = lseek(bp->fd, 0, SEEK_END) / PAGE;
    bp->nframes = nframes; bp->policy = policy;
    bp->f = calloc(nframes, sizeof *bp->f);
    if (posix_memalign((void **)&bp->mem, PAGE, (size_t)nframes * PAGE)) exit(1);
    grow(bp, bp->npages + 1);
    return bp;
}

static void writeback(Pool *bp, int i) {
    if (pwrite(bp->fd, bp->mem + (size_t)i * PAGE, PAGE, (off_t)bp->f[i].page * PAGE) != PAGE) { perror("pwrite"); exit(1); }
    bp->f[i].dirty = 0; bp->writes++;
    if (bp->f[i].page >= bp->fpages) bp->fpages = bp->f[i].page + 1;
}

static int victim(Pool *bp) {
    if (bp->used < bp->nframes) return bp->used++;                            /* a never-used frame first */
    if (bp->policy == CLOCK) {
        for (int sweeps = 0; sweeps < 2 * bp->nframes + 1; sweeps++) {
            Frame *f = &bp->f[bp->hand]; int i = bp->hand; bp->hand = (bp->hand + 1) % bp->nframes;
            if (f->pin) continue;
            if (f->ref) { f->ref = 0; continue; }                               /* second chance */
            return i;
        }
        return -1;
    }
    int best = -1; uint64_t bk = UINT64_MAX, bl = UINT64_MAX;
    for (int i = 0; i < bp->nframes; i++) {
        if (bp->f[i].pin) continue;
        uint32_t pg = bp->f[i].page;
        uint64_t k = bp->policy == LRU ? bp->last[pg] : bp->prev[pg];         /* LRU2: 2nd-latest use, 0 if none */
        if (k < bk || (k == bk && bp->last[pg] < bl)) { best = i; bk = k; bl = bp->last[pg]; }
    }
    return best;
}

static uint8_t *bp_fetch(Pool *bp, uint32_t page) {     /* pin a page, reading it if needed */
    grow(bp, page); bp->tick++;
    bp->prev[page] = bp->last[page]; bp->last[page] = bp->tick;
    int i = bp->where[page];
    if (i >= 0) { bp->hits++; bp->f[i].pin++; bp->f[i].ref = 1; return bp->mem + (size_t)i * PAGE; }
    bp->misses++;
    if ((i = victim(bp)) < 0) { fprintf(stderr, "buffer pool: every frame is pinned\n"); exit(1); }
    Frame *f = &bp->f[i];
    if (f->valid) { if (f->dirty) writeback(bp, i); bp->where[f->page] = -1; }
    uint8_t *m = bp->mem + (size_t)i * PAGE;
    if (page < bp->fpages) {                          /* on disk: read it; never written: zeros */
        if (pread(bp->fd, m, PAGE, (off_t)page * PAGE) != PAGE) { perror("pread"); exit(1); }
        bp->reads++;
    } else memset(m, 0, PAGE);
    *f = (Frame){page, 1, 0, 1, 1}; bp->where[page] = i;
    return m;
}

static void bp_unpin(Pool *bp, uint32_t page, int dirty) {
    Frame *f = &bp->f[bp->where[page]];
    f->pin--; f->dirty |= dirty;
}

static inline uint32_t bp_alloc(Pool *bp) { return bp->npages++; }   /* a new page at the end of the file */

static void bp_flush(Pool *bp) {
    for (int i = 0; i < bp->nframes; i++) if (bp->f[i].valid && bp->f[i].dirty) writeback(bp, i);
    fsync(bp->fd);
}

static void bp_close(Pool *bp) {
    bp_flush(bp); close(bp->fd);
    free(bp->f); free(bp->mem); free(bp->where); free(bp->last); free(bp->prev); free(bp);
}
