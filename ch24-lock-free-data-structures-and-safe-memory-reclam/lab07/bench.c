/* bench.c - a stack protected by a mutex versus the tagged lock-free stack of Lab 2:
 * throughput, and worst-case operation latency when one thread is delayed mid-operation.
 * Usage: ./bench mutex|lockfree THREADS SECONDS [delay]
 * With "delay", an extra thread repeatedly sleeps 2 ms in the middle of an operation:
 * holding the mutex, or between reading the top and its CAS. */
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define NODES 1024
#define NIL 0xffffffffu
static uint32_t next_of[NODES];		/* the node pool, shared by both stacks */
static int lockfree;
static atomic_int stop;

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

/* ---- mutex stack ---- */
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static uint32_t mtop = NIL;
static void m_push(uint32_t n, int nap)
{
	pthread_mutex_lock(&m);
	if (nap) usleep(2000);			/* delayed while holding the lock */
	next_of[n] = mtop;
	mtop = n;
	pthread_mutex_unlock(&m);
}
static uint32_t m_pop(void)
{
	pthread_mutex_lock(&m);
	uint32_t n = mtop;
	if (n != NIL) mtop = next_of[n];
	pthread_mutex_unlock(&m);
	return n;
}

/* ---- tagged lock-free stack (Lab 2) ---- */
static _Atomic uint64_t ltop;
static inline uint64_t mk(uint64_t old, uint32_t i) { return ((old >> 32) + 1) << 32 | i; }
static void l_push(uint32_t n, int nap)
{
	uint64_t old = atomic_load_explicit(&ltop, memory_order_relaxed);
	for (;;) {
		__atomic_store_n(&next_of[n], (uint32_t)old, __ATOMIC_RELAXED);
		if (nap) { usleep(2000); nap = 0; }	/* delayed between read and CAS */
		if (atomic_compare_exchange_weak_explicit(&ltop, &old, mk(old, n),
							  memory_order_release, memory_order_relaxed))
			return;
	}
}
static uint32_t l_pop(void)
{
	uint64_t old = atomic_load_explicit(&ltop, memory_order_acquire);
	for (;;) {
		uint32_t i = (uint32_t)old;
		if (i == NIL) return NIL;
		uint32_t nx = __atomic_load_n(&next_of[i], __ATOMIC_RELAXED);
		if (atomic_compare_exchange_weak_explicit(&ltop, &old, mk(old, nx),
							  memory_order_acquire, memory_order_acquire))
			return i;
	}
}

static void push(uint32_t n, int nap) { if (lockfree) l_push(n, nap); else m_push(n, nap); }
static uint32_t pop(void) { return lockfree ? l_pop() : m_pop(); }

struct wstat { long ops, slow; double worst; char pad[40]; };

static void *worker(void *arg)
{
	struct wstat *st = arg;
	while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
		double t0 = now();
		uint32_t n = pop();
		if (n != NIL) push(n, 0);
		double d = now() - t0;
		if (d > st->worst) st->worst = d;
		if (d > 1e-3) st->slow++;		/* operations that took over 1 ms */
		st->ops++;
	}
	return NULL;
}

static void *delayer(void *arg)
{
	(void)arg;
	while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
		uint32_t n = pop();
		if (n != NIL) push(n, 1);		/* this push takes a 2 ms nap */
		usleep(8000);
	}
	return NULL;
}

int main(int argc, char **argv)
{
	if (argc < 4) { fprintf(stderr, "usage: %s mutex|lockfree THREADS SECONDS [delay]\n", argv[0]); return 2; }
	lockfree = !strcmp(argv[1], "lockfree");
	int nt = atoi(argv[2]);
	double secs = atof(argv[3]);
	int delay = argc > 4;
	atomic_store(&ltop, NIL);
	for (uint32_t i = 0; i < NODES; i++) push(i, 0);
	pthread_t t[16], d;
	struct wstat st[16];
	memset(st, 0, sizeof st);
	for (int i = 0; i < nt; i++) pthread_create(&t[i], NULL, worker, &st[i]);
	if (delay) pthread_create(&d, NULL, delayer, NULL);
	usleep(secs * 1e6);
	atomic_store(&stop, 1);
	long ops = 0, slow = 0;
	double worst = 0;
	for (int i = 0; i < nt; i++) {
		pthread_join(t[i], NULL);
		ops += st[i].ops;
		slow += st[i].slow;
		if (st[i].worst > worst) worst = st[i].worst;
	}
	if (delay) pthread_join(d, NULL);
	int count = 0;				/* every node must still be on the stack */
	for (uint32_t p = lockfree ? (uint32_t)atomic_load(&ltop) : mtop; p != NIL && count <= NODES; p = next_of[p])
		count++;
	printf("%-8s %d threads%s: %6.2f M pop+push/s, %4ld ops over 1 ms, worst %8.1f us, %d nodes\n",
	       argv[1], nt, delay ? " + delayed" : "", ops / secs / 1e6, slow, worst * 1e6, count);
	return count != NODES;
}
