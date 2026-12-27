/* timers.h - two timer queues with the same interface: a hierarchical timing wheel and a binary heap. */
#include <stdint.h>
typedef void (*fire_fn)(uint32_t id, uint64_t tick);
struct tq;                                         /* opaque */
struct tq *tq_new(uint32_t max_timers, fire_fn fire);
void tq_add(struct tq *q, uint32_t id, uint64_t expires);   /* id < max_timers, not already active */
void tq_cancel(struct tq *q, uint32_t id);                  /* no-op if not active */
void tq_advance(struct tq *q, uint64_t to);                 /* fire everything with expires <= to */
