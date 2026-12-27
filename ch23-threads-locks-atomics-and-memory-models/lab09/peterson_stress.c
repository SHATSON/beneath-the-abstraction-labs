/* peterson_stress.c - the same Peterson lock, run natively a million times per thread */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#ifndef WEAK
#define ST memory_order_seq_cst
#define LD memory_order_seq_cst
#else
#define ST memory_order_release
#define LD memory_order_acquire
#endif

static atomic_int flag[2], turn, in_cs;
static long violations;

static void *thread(void *arg)
{
	int me = (int)(long)arg, other = 1 - me;
	for (long i = 0; i < 1000000; i++) {
		atomic_store_explicit(&flag[me], 1, ST);
		atomic_store_explicit(&turn, other, ST);
		while (atomic_load_explicit(&flag[other], LD) && atomic_load_explicit(&turn, LD) == other)
			;
		if (atomic_fetch_add_explicit(&in_cs, 1, memory_order_relaxed) != 0)
			__atomic_fetch_add(&violations, 1, __ATOMIC_RELAXED);
		atomic_fetch_sub_explicit(&in_cs, 1, memory_order_relaxed);
		atomic_store_explicit(&flag[me], 0, ST);
	}
	return NULL;
}

int main(void)
{
	pthread_t a, b;
	pthread_create(&a, NULL, thread, (void *)0L);
	pthread_create(&b, NULL, thread, (void *)1L);
	pthread_join(a, NULL);
	pthread_join(b, NULL);
	printf("%s: %ld mutual-exclusion violations in 2,000,000 entries\n",
#ifdef WEAK
	       "release/acquire",
#else
	       "seq_cst",
#endif
	       violations);
	return violations != 0;
}
