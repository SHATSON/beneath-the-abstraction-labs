/* seqlock.h - a sequence lock for one writer and many readers (C11 version after
 * H.-J. Boehm, "Can Seqlocks Get Along With Programming Language Memory Models?", 2012).
 * The protected data are relaxed atomics, so racing reads are not undefined behaviour.
 * Test mutations: -DNO_RECHECK, -DNO_RFENCE (reader fence), -DNO_WFENCE (writer fence). */
#include <stdatomic.h>

#ifndef WORDS
#define WORDS 8
#endif
struct seqlock {
	atomic_uint seq;			/* odd while a write is in progress */
	atomic_long data[WORDS];
};

static inline void seq_write(struct seqlock *s, const long *v)
{
	unsigned q = atomic_load_explicit(&s->seq, memory_order_relaxed);
	atomic_store_explicit(&s->seq, q + 1, memory_order_relaxed);	/* now odd */
#ifndef NO_WFENCE
	atomic_thread_fence(memory_order_release);	/* the odd seq is visible before any data */
#endif
	for (int i = 0; i < WORDS; i++)
		atomic_store_explicit(&s->data[i], v[i], memory_order_relaxed);
	atomic_store_explicit(&s->seq, q + 2, memory_order_release);	/* even again */
}

/* one attempt: returns 1 and a consistent snapshot in v, or 0 if a write interfered */
static inline int seq_read_try(struct seqlock *s, long *v)
{
	unsigned q1 = atomic_load_explicit(&s->seq, memory_order_acquire);
	if (q1 & 1)
		return 0;				/* a write is in progress */
	for (int i = 0; i < WORDS; i++)
		v[i] = atomic_load_explicit(&s->data[i], memory_order_relaxed);
#ifndef NO_RECHECK
#ifndef NO_RFENCE
	atomic_thread_fence(memory_order_acquire);	/* data reads before the re-check */
#endif
	unsigned q2 = atomic_load_explicit(&s->seq, memory_order_relaxed);
	return q1 == q2;
#else
	return 1;				/* BUG: never checks that no write overlapped */
#endif
}

/* retry until a consistent snapshot is read; returns the number of retries */
static inline int seq_read(struct seqlock *s, long *v)
{
	int retries = 0;
	while (!seq_read_try(s, v))
		retries++;
	return retries;
}
