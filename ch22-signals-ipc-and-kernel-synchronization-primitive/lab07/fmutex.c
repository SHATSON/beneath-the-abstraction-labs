#define _GNU_SOURCE
/* fmutex.c - mutexes built directly on the futex system call, compared with
 * a spinlock and with glibc's pthread_mutex.
 * Usage: ./fmutex spin|wake_always|futex|pthread|broken [threads] [iterations] */
#include <linux/futex.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#ifdef HG					/* build with -DHG to tell Helgrind about lock 3 */
#include <valgrind/helgrind.h>
#else
#define ANNOTATE_RWLOCK_ACQUIRED(lock, w)
#define ANNOTATE_RWLOCK_RELEASED(lock, w)
#endif

static _Atomic long nwait, nwake;		/* futex system calls made */

static void futex_wait(_Atomic int *f, int val)
{
	nwait++;
	syscall(SYS_futex, f, FUTEX_WAIT_PRIVATE, val, NULL, NULL, 0);
}
static void futex_wake(_Atomic int *f, int n)
{
	nwake++;
	syscall(SYS_futex, f, FUTEX_WAKE_PRIVATE, n, NULL, NULL, 0);
}

/* 1. spinlock: never sleeps */
static void spin_lock(_Atomic int *f)
{
	while (atomic_exchange_explicit(f, 1, memory_order_acquire))
		while (atomic_load_explicit(f, memory_order_relaxed))
			__builtin_ia32_pause();
}
static void spin_unlock(_Atomic int *f) { atomic_store_explicit(f, 0, memory_order_release); }

/* 2. 0 = unlocked, 1 = locked. Correct, but unlock always makes a system call. */
static void wa_lock(_Atomic int *f)
{
	int c;
	while ((c = 0, !atomic_compare_exchange_strong(f, &c, 1)))
		futex_wait(f, 1);		/* sleeps only if *f is still 1 */
}
static void wa_unlock(_Atomic int *f)
{
	atomic_store(f, 0);
	futex_wake(f, 1);
}

/* 3. 0 = unlocked, 1 = locked with no waiters, 2 = locked, maybe waiters.
 * The design of Drepper's "Futexes Are Tricky", mutex 3. */
static void fu_lock(_Atomic int *f)
{
	int c = 0;
	if (atomic_compare_exchange_strong(f, &c, 1))
		goto out;			/* fast path: no system call */
	if (c != 2)
		c = atomic_exchange(f, 2);
	while (c != 0) {
		futex_wait(f, 2);
		c = atomic_exchange(f, 2);	/* we may have waiters behind us: stay at 2 */
	}
out:
	ANNOTATE_RWLOCK_ACQUIRED(f, 1);
}
static void fu_unlock(_Atomic int *f)
{
	ANNOTATE_RWLOCK_RELEASED(f, 1);
	if (atomic_exchange(f, 0) == 2)		/* someone may be sleeping */
		futex_wake(f, 1);
}

/* 4. broken: mutex 3, but the unlock wakes a sleeper before it releases the lock */
static void br_unlock(_Atomic int *f)
{
	if (atomic_load(f) == 2)
		futex_wake(f, 1);
	atomic_store(f, 0);
}

static _Atomic int lockword;
static pthread_mutex_t pm = PTHREAD_MUTEX_INITIALIZER;
static long counter;				/* protected by the lock; deliberately not atomic */
static long iters = 1000000;
static int kind;

static void *worker(void *arg)
{
	(void)arg;
	for (long i = 0; i < iters; i++) {
		switch (kind) {
		case 0: spin_lock(&lockword); counter++; spin_unlock(&lockword); break;
		case 1: wa_lock(&lockword); counter++; wa_unlock(&lockword); break;
		case 2: fu_lock(&lockword); counter++; fu_unlock(&lockword); break;
		case 3: pthread_mutex_lock(&pm); counter++; pthread_mutex_unlock(&pm); break;
		case 4: fu_lock(&lockword); counter++; br_unlock(&lockword); break;
		}
	}
	return NULL;
}

int main(int argc, char **argv)
{
	const char *names[] = { "spin", "wake_always", "futex", "pthread", "broken" };
	kind = -1;
	for (int i = 0; i < 5; i++)
		if (argc > 1 && !strcmp(argv[1], names[i])) kind = i;
	if (kind < 0) { fprintf(stderr, "usage: %s spin|wake_always|futex|pthread|broken [threads] [iters]\n", argv[0]); return 2; }
	int nt = argc > 2 ? atoi(argv[2]) : 4;
	if (argc > 3) iters = atol(argv[3]);

	pthread_t t[64];
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	for (int i = 0; i < nt; i++)
		pthread_create(&t[i], NULL, worker, NULL);
	for (int i = 0; i < nt; i++)
		pthread_join(t[i], NULL);
	clock_gettime(CLOCK_MONOTONIC, &b);
	double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
	printf("%-11s %2d threads: counter %ld (expected %ld) in %.3f s, %5.1f ns/op, futex wait %ld wake %ld\n",
	       names[kind], nt, counter, nt * iters, s, s / (nt * iters) * 1e9, (long)nwait, (long)nwake);
	return counter != nt * iters;
}
