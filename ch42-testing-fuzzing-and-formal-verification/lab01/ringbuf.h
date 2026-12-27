/* ringbuf.h - a growable ring buffer of ints, the code under test for Labs 1-3. */
#ifndef RINGBUF_H
#define RINGBUF_H
#include <stddef.h>
typedef struct { int *data; size_t cap, head, len; } ringbuf;
int    rb_init(ringbuf *r, size_t cap);           /* 0 on success */
void   rb_free(ringbuf *r);
int    rb_push(ringbuf *r, int v);                /* grows when full; 0 on success */
int    rb_pop(ringbuf *r, int *out);              /* oldest first; -1 when empty */
int    rb_peek(const ringbuf *r, size_t i, int *out);   /* i-th oldest; -1 if out of range */
size_t rb_len(const ringbuf *r);
#endif
