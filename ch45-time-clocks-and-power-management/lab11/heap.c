/* heap.c - a binary min-heap of timers ordered by expiry, with a position index so cancel is O(log n). */
#include <stdlib.h>
#include "timers.h"
struct tq { uint32_t *h, *pos, n; uint64_t *exp, now; fire_fn fire; };   /* pos[id] = index in h, or ~0 */
static void swap(struct tq *q, uint32_t a, uint32_t b) {
    uint32_t t = q->h[a]; q->h[a] = q->h[b]; q->h[b] = t; q->pos[q->h[a]] = a; q->pos[q->h[b]] = b;
}
static void up(struct tq *q, uint32_t i) {
    while (i && q->exp[q->h[(i - 1) / 2]] > q->exp[q->h[i]]) { swap(q, i, (i - 1) / 2); i = (i - 1) / 2; }
}
static void down(struct tq *q, uint32_t i) {
    for (;;) {
        uint32_t l = 2 * i + 1, r = l + 1, m = i;
        if (l < q->n && q->exp[q->h[l]] < q->exp[q->h[m]]) m = l;
        if (r < q->n && q->exp[q->h[r]] < q->exp[q->h[m]]) m = r;
        if (m == i) return;
        swap(q, i, m); i = m;
    }
}
static void remove_at(struct tq *q, uint32_t i) {
    uint32_t id = q->h[i]; q->n--;
    if (i != q->n) { swap(q, i, q->n); down(q, i); up(q, i); }
    q->pos[id] = ~0u;
}
struct tq *tq_new(uint32_t max, fire_fn fire) {
    struct tq *q = calloc(1, sizeof *q);
    q->h = malloc(max * 4); q->pos = malloc(max * 4); q->exp = malloc(max * 8); q->fire = fire;
    for (uint32_t i = 0; i < max; i++) q->pos[i] = ~0u;
    return q;
}
void tq_add(struct tq *q, uint32_t id, uint64_t expires) {
    q->exp[id] = expires; q->h[q->n] = id; q->pos[id] = q->n; up(q, q->n++);
}
void tq_cancel(struct tq *q, uint32_t id) { if (q->pos[id] != ~0u) remove_at(q, q->pos[id]); }
void tq_advance(struct tq *q, uint64_t to) {
    while (q->n && q->exp[q->h[0]] <= to) {
        uint32_t id = q->h[0]; uint64_t e = q->exp[id];
        remove_at(q, 0); q->fire(id, e > q->now ? e : q->now);
    }
    q->now = to;
}
