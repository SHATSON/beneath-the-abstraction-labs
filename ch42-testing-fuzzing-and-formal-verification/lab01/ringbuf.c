/* ringbuf.c - a growable ring buffer of ints (Labs 1-3). */
#include <stdlib.h>
#include <string.h>
#include "ringbuf.h"

int rb_init(ringbuf *r, size_t cap) {
    if (cap == 0) cap = 1;
    r->data = malloc(cap * sizeof *r->data);
    if (!r->data) return -1;
    r->cap = cap; r->head = 0; r->len = 0;
    return 0;
}

void rb_free(ringbuf *r) { free(r->data); r->data = NULL; r->cap = r->len = r->head = 0; }

static int grow(ringbuf *r) {
    size_t ncap = r->cap * 2;
    int *nd = realloc(r->data, ncap * sizeof *nd);
    if (!nd) return -1;
    if (r->head + r->len > r->cap) {                     /* contents wrap around the end */
        size_t seg = r->cap - r->head;                    /* elements from head to the old end */
        memmove(nd + ncap - seg, nd + r->head, seg * sizeof *nd);   /* slide them to the new end */
    }
    r->data = nd; r->cap = ncap;
    return 0;
}

int rb_push(ringbuf *r, int v) {
    if (r->len == r->cap && grow(r) != 0) return -1;
    r->data[(r->head + r->len) % r->cap] = v;
    r->len++;
    return 0;
}

int rb_pop(ringbuf *r, int *out) {
    if (r->len == 0) return -1;
    *out = r->data[r->head];
    r->head = (r->head + 1) % r->cap;
    r->len--;
    return 0;
}

int rb_peek(const ringbuf *r, size_t i, int *out) {
    if (i >= r->len) return -1;
    *out = r->data[(r->head + i) % r->cap];
    return 0;
}

size_t rb_len(const ringbuf *r) { return r->len; }
