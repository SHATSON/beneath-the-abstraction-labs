/* lfhash.h - fixed-capacity lock-free hash map, open addressing with linear probing.
 * Keys and values are nonzero 64-bit integers; 0 marks an empty key or a missing value.
 * A key, once placed in a slot, never moves and is never removed: deletion writes the value 0
 * (a tombstone that a later put of the same key revives). No resizing. */
#include <stdatomic.h>
#include <stdint.h>

#define LF_CAP (1u << 20)		/* power of two; keep the load factor below ~0.7 */

struct lf_slot { _Atomic uint64_t key, value; };
struct lfhash { struct lf_slot s[LF_CAP]; };

static inline uint64_t lf_mix(uint64_t k)	/* splitmix64 finaliser: spread the keys */
{
	k ^= k >> 30; k *= 0xbf58476d1ce4e5b9ULL;
	k ^= k >> 27; k *= 0x94d049bb133111ebULL;
	return k ^ (k >> 31);
}

/* Find k's slot, claiming an empty one if claim is set. Returns NULL if absent (or full). */
static struct lf_slot *lf_find(struct lfhash *h, uint64_t k, int claim)
{
	for (uint32_t i = lf_mix(k) & (LF_CAP - 1), n = 0; n < LF_CAP; i = (i + 1) & (LF_CAP - 1), n++) {
		struct lf_slot *s = &h->s[i];
		uint64_t cur = atomic_load_explicit(&s->key, memory_order_acquire);
		if (cur == k)
			return s;
		if (cur == 0) {
			if (!claim)
				return NULL;	/* keys are never removed, so k is not further on */
			if (atomic_compare_exchange_strong_explicit(&s->key, &cur, k,
					memory_order_acq_rel, memory_order_acquire))
				return s;	/* we claimed it */
#ifndef BUG_NO_RECHECK
			if (cur == k)
				return s;	/* another thread claimed it for the same key */
#endif
		}
	}
	return NULL;
}

static inline void lf_put(struct lfhash *h, uint64_t k, uint64_t v)
{
	struct lf_slot *s = lf_find(h, k, 1);
	if (s) atomic_store_explicit(&s->value, v, memory_order_release);
}

/* Returns the value, or 0 if absent. A key whose value is still 0 counts as absent:
 * put linearizes at its value store, not at the key CAS. */
static inline uint64_t lf_get(struct lfhash *h, uint64_t k)
{
	struct lf_slot *s = lf_find(h, k, 0);
	return s ? atomic_load_explicit(&s->value, memory_order_acquire) : 0;
}

static inline void lf_del(struct lfhash *h, uint64_t k)
{
	struct lf_slot *s = lf_find(h, k, 0);
	if (s) atomic_store_explicit(&s->value, 0, memory_order_release);
}
