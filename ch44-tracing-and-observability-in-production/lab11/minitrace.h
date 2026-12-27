/* minitrace.h - a minimal tracer: one lock-free single-producer/single-consumer ring per thread.
 * The traced thread is the only writer of `head`, the consumer the only writer of `tail`, so no
 * locks and no atomic read-modify-write are needed: one release store publishes each event. */
#include <stdatomic.h>
#include <stdint.h>
#include <time.h>
#ifndef RING_EVENTS
#define RING_EVENTS 65536                        /* power of two: index = seq & (RING_EVENTS - 1) */
#endif
#define MAX_THREADS 64

struct event { uint64_t ts; uint32_t id; uint32_t tid; uint64_t seq; uint64_t arg; };  /* 32 bytes */

struct ring {
    _Alignas(64) _Atomic uint64_t head;          /* next sequence number to write (producer) */
    _Alignas(64) _Atomic uint64_t tail;          /* next sequence number to read (consumer) */
    _Alignas(64) uint64_t dropped;               /* producer-only: events lost because the ring was full */
    uint64_t next_seq;                           /* producer-only: sequence number given to every event */
    uint32_t index;                              /* which thread's ring this is */
    struct event ev[RING_EVENTS];
};

extern struct ring *_Atomic rings[MAX_THREADS];
extern _Atomic int nrings;
extern _Thread_local struct ring *my_ring;
struct ring *mt_register(void);

static inline uint64_t mt_now(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + t.tv_nsec;
}

static inline void mt_trace(uint32_t id, uint64_t arg) {
    struct ring *r = my_ring;
    uint64_t seq = r->next_seq++;                /* counts every attempt, so the consumer sees gaps */
    uint64_t h = atomic_load_explicit(&r->head, memory_order_relaxed);
    uint64_t t = atomic_load_explicit(&r->tail, memory_order_acquire);
    if (h - t == RING_EVENTS) { r->dropped++; return; }          /* full: discard, never block */
    struct event *e = &r->ev[h & (RING_EVENTS - 1)];
    e->ts = mt_now(); e->id = id; e->tid = r->index; e->seq = seq; e->arg = arg;
    atomic_store_explicit(&r->head, h + 1, memory_order_release);  /* publish the filled slot */
}
