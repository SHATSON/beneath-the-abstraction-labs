#define _GNU_SOURCE
/* fairlocks.c - test-and-test-and-set, ticket and MCS spinlocks, plus pthread_mutex:
 * throughput and fairness. Usage: ./fairlocks tas|ticket|mcs|mutex THREADS [yield]
 * With "yield", spinners call sched_yield() after 100 spins. */
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SECONDS 0.5
#define CS_WORK 50			/* iterations of work inside the critical section */

static int kind, yield_after_spin;
static atomic_int stop;
static long shared_counter;		/* protected by the lock */

static inline void relax(int *spins)
{
	__builtin_ia32_pause();
	if (yield_after_spin && ++*spins >= 100) {
		*spins = 0;
		sched_yield();
	}
}

/* 1. test-and-test-and-set: spin reading, then try to swap */
static atomic_int tas;
static void tas_lock(void)
{
	int spins = 0;
	for (;;) {
		if (!atomic_exchange_explicit(&tas, 1, memory_order_acquire)) return;
		while (atomic_load_explicit(&tas, memory_order_relaxed)) relax(&spins);
	}
}
static void tas_unlock(void) { atomic_store_explicit(&tas, 0, memory_order_release); }

/* 2. ticket lock: take a number, wait until it is served (FIFO) */
static struct { _Alignas(64) atomic_uint next; _Alignas(64) atomic_uint serving; } tk;
static void ticket_lock(void)
{
	int spins = 0;
	unsigned me = atomic_fetch_add_explicit(&tk.next, 1, memory_order_relaxed);
	while (atomic_load_explicit(&tk.serving, memory_order_acquire) != me) relax(&spins);
}
static void ticket_unlock(void)
{
	unsigned s = atomic_load_explicit(&tk.serving, memory_order_relaxed);
	atomic_store_explicit(&tk.serving, s + 1, memory_order_release);
}

/* 3. MCS lock: a queue of nodes; each waiter spins on its own node */
struct mcs_node { _Alignas(64) struct mcs_node *_Atomic next; atomic_int locked; };
static struct mcs_node *_Atomic mcs_tail;
static void mcs_lock(struct mcs_node *me)
{
	int spins = 0;
	atomic_store_explicit(&me->next, NULL, memory_order_relaxed);
	atomic_store_explicit(&me->locked, 1, memory_order_relaxed);
	struct mcs_node *prev = atomic_exchange_explicit(&mcs_tail, me, memory_order_acq_rel);
	if (!prev) return;				/* the queue was empty: ours */
	atomic_store_explicit(&prev->next, me, memory_order_release);
	while (atomic_load_explicit(&me->locked, memory_order_acquire)) relax(&spins);
}
static void mcs_unlock(struct mcs_node *me)
{
	int spins = 0;
	struct mcs_node *succ = atomic_load_explicit(&me->next, memory_order_acquire);
	if (!succ) {
		struct mcs_node *expected = me;		/* no successor visible: try to empty the queue */
		if (atomic_compare_exchange_strong_explicit(&mcs_tail, &expected, NULL,
							    memory_order_acq_rel, memory_order_relaxed))
			return;
		while (!(succ = atomic_load_explicit(&me->next, memory_order_acquire)))
			relax(&spins);			/* a successor is linking itself in */
	}
	atomic_store_explicit(&succ->locked, 0, memory_order_release);
}

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;

struct stats { _Alignas(64) long acquisitions; };

static void *worker(void *arg)
{
	struct stats *st = arg;
	struct mcs_node node;
	while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
		switch (kind) {
		case 0: tas_lock(); break;
		case 1: ticket_lock(); break;
		case 2: mcs_lock(&node); break;
		case 3: pthread_mutex_lock(&mtx); break;
		}
		for (int i = 0; i < CS_WORK; i++)	/* a short critical section */
			{ shared_counter++; __asm__ volatile("" ::: "memory"); }
		switch (kind) {
		case 0: tas_unlock(); break;
		case 1: ticket_unlock(); break;
		case 2: mcs_unlock(&node); break;
		case 3: pthread_mutex_unlock(&mtx); break;
		}
		st->acquisitions++;
	}
	return NULL;
}

int main(int argc, char **argv)
{
	const char *names[] = { "tas", "ticket", "mcs", "mutex" };
	if (argc < 3) { fprintf(stderr, "usage: %s tas|ticket|mcs|mutex THREADS [yield]\n", argv[0]); return 2; }
	kind = -1;
	for (int i = 0; i < 4; i++)
		if (!strcmp(argv[1], names[i])) kind = i;
	int nt = atoi(argv[2]);
	yield_after_spin = argc > 3 && !strcmp(argv[3], "yield");
	pthread_t t[64];
	static struct stats st[64];
	for (int i = 0; i < nt; i++)
		pthread_create(&t[i], NULL, worker, &st[i]);
	usleep(SECONDS * 1e6);
	atomic_store(&stop, 1);
	long total = 0, mn = -1, mx = 0;
	double sumsq = 0;
	for (int i = 0; i < nt; i++) {
		pthread_join(t[i], NULL);
		long a = st[i].acquisitions;
		total += a;
		sumsq += (double)a * a;
		if (mn < 0 || a < mn) mn = a;
		if (a > mx) mx = a;
	}
	/* Jain's fairness index: 1 = perfectly even, 1/n = one thread got everything */
	double jain = (double)total * total / (nt * sumsq);
	printf("%-6s %d threads%s: %7.3f M acquisitions/s, per thread min %ld max %ld, Jain %.3f, counter %s\n",
	       names[kind], nt, yield_after_spin ? " (yield)" : "", total / SECONDS / 1e6, mn, mx, jain,
	       shared_counter == total * CS_WORK ? "ok" : "WRONG");
	return shared_counter != total * CS_WORK;
}
