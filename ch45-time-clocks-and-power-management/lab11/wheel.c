/* wheel.c - a hierarchical timing wheel (Varghese and Lauck, 1987), like the Linux kernel's timer wheel:
 * LEVELS wheels of 64 slots; level k covers 64^(k+1) ticks. Add and cancel are O(1); each tick looks at
 * one slot, and every 64^k ticks a level-k slot is "cascaded" down into finer levels. */
#include <stdlib.h>
#include "timers.h"
#define BITS 6
#define SLOTS (1 << BITS)
#define LEVELS 4                                   /* 64^4 = 16.7 million ticks of range */
struct node { uint32_t next, prev; uint64_t expires; uint8_t active, lvl, slot; };
struct tq { struct node *n; uint32_t head[LEVELS][SLOTS]; uint64_t now; fire_fn fire; };
#define NIL UINT32_MAX

static void link(struct tq *q, uint32_t id) {
    uint64_t e = q->n[id].expires, delta = e > q->now ? e - q->now : 0;
    int lvl = 0;
    while (lvl < LEVELS - 1 && delta >= (1ULL << (BITS * (lvl + 1)))) lvl++;   /* the coarsest level needed */
    uint32_t slot = (e >> (BITS * lvl)) & (SLOTS - 1);
    uint32_t *h = &q->head[lvl][slot];
    q->n[id].lvl = lvl; q->n[id].slot = slot;              /* remembered, so cancel is O(1) */
    q->n[id].prev = NIL; q->n[id].next = *h;
    if (*h != NIL) q->n[*h].prev = id;
    *h = id;
}
static void unlink_node(struct tq *q, uint32_t id, uint32_t *head) {
    struct node *x = &q->n[id];
    if (x->prev != NIL) q->n[x->prev].next = x->next; else *head = x->next;
    if (x->next != NIL) q->n[x->next].prev = x->prev;
}
struct tq *tq_new(uint32_t max, fire_fn fire) {
    struct tq *q = calloc(1, sizeof *q); q->n = calloc(max, sizeof *q->n); q->fire = fire;
    for (int l = 0; l < LEVELS; l++) for (int s = 0; s < SLOTS; s++) q->head[l][s] = NIL;
    return q;
}
void tq_add(struct tq *q, uint32_t id, uint64_t expires) {
    q->n[id].expires = expires; q->n[id].active = 1; link(q, id);
}
void tq_cancel(struct tq *q, uint32_t id) {
    if (!q->n[id].active) return;
    unlink_node(q, id, &q->head[q->n[id].lvl][q->n[id].slot]); q->n[id].active = 0;
}
void tq_advance(struct tq *q, uint64_t to) {
    while (q->now < to) {
        q->now++;
        for (int lvl = 1; lvl < LEVELS; lvl++) {             /* cascade when the finer levels wrap */
            if (q->now & ((1ULL << (BITS * lvl)) - 1)) break;
            uint32_t *h = &q->head[lvl][(q->now >> (BITS * lvl)) & (SLOTS - 1)], i = *h; *h = NIL;
            while (i != NIL) { uint32_t nx = q->n[i].next; link(q, i); i = nx; }
        }
        uint32_t *h = &q->head[0][q->now & (SLOTS - 1)], i = *h; *h = NIL;
        while (i != NIL) {
            uint32_t nx = q->n[i].next;
            if (q->n[i].expires <= q->now) { q->n[i].active = 0; q->fire(i, q->now); }
            else link(q, i);                                 /* belongs to a later lap */
            i = nx;
        }
    }
}
