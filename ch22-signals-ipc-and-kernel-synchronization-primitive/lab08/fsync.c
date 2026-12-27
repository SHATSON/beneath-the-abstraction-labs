#define _GNU_SOURCE
/* fsync.c - a condition variable and a counting semaphore built on futexes,
 * each used for a bounded queue with several producers and consumers.
 * Usage: ./fsync cond|cond_if|sem|pthread [producers] [consumers] */
#include <linux/futex.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static _Atomic long nsys;			/* futex calls made by our primitives */
static void futex_wait(_Atomic int *f, int val)
{ nsys++; syscall(SYS_futex, f, FUTEX_WAIT_PRIVATE, val, NULL, NULL, 0); }
static void futex_wake(_Atomic int *f, int n)
{ nsys++; syscall(SYS_futex, f, FUTEX_WAKE_PRIVATE, n, NULL, NULL, 0); }

/* ---- the three-state mutex of Lab 7 ---- */
typedef struct { _Atomic int v; } mutex;
static void lock(mutex *m)
{
	int c = 0;
	if (atomic_compare_exchange_strong(&m->v, &c, 1)) return;
	if (c != 2) c = atomic_exchange(&m->v, 2);
	while (c != 0) { futex_wait(&m->v, 2); c = atomic_exchange(&m->v, 2); }
}
static void unlock(mutex *m)
{
	if (atomic_exchange(&m->v, 0) == 2) futex_wake(&m->v, 1);
}

/* ---- condition variable: a sequence number that every signal changes ---- */
typedef struct { _Atomic int seq; } cond;
static void cond_wait(cond *c, mutex *m)
{
	int seq = atomic_load(&c->seq);		/* read while still holding the mutex */
	unlock(m);
	futex_wait(&c->seq, seq);		/* returns at once if a signal came in between */
	lock(m);
}
static void cond_signal(cond *c)    { atomic_fetch_add(&c->seq, 1); futex_wake(&c->seq, 1); }

/* ---- counting semaphore: the count is the futex word ---- */
typedef struct { _Atomic int value, waiters; } sema;
static void sem_down(sema *s)
{
	for (;;) {
		int v = atomic_load(&s->value);
		while (v > 0)
			if (atomic_compare_exchange_weak(&s->value, &v, v - 1))
				return;
		atomic_fetch_add(&s->waiters, 1);
		futex_wait(&s->value, 0);	/* sleeps only while the count is 0 */
		atomic_fetch_sub(&s->waiters, 1);
	}
}
static void sem_up(sema *s)
{
	atomic_fetch_add(&s->value, 1);
	if (atomic_load(&s->waiters))		/* skip the system call if nobody sleeps */
		futex_wake(&s->value, 1);
}

/* ---- the bounded queue ---- */
#define QSIZE 8
#define ITEMS 200000				/* per producer */
/* Not static: GCC's IPA-reference pass proves that cond_wait() cannot touch a
 * static whose address is never taken, ignoring other threads, and hoists the
 * load of qcount out of the wait loop (see the lab text). */
long q[QSIZE];
int qhead, qtail, qcount;
static int mode;				/* 0 cond, 1 cond_if, 2 sem, 3 pthread */
static mutex m;
static cond notfull, notempty;
static sema slots = { QSIZE, 0 }, items = { 0, 0 };
static pthread_mutex_t pm = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t pnotfull = PTHREAD_COND_INITIALIZER, pnotempty = PTHREAD_COND_INITIALIZER;
static _Atomic long underflows;

static void put(long x)
{
	if (mode == 2) {
		sem_down(&slots);
		lock(&m); q[qtail] = x; qtail = (qtail + 1) % QSIZE; qcount++; unlock(&m);
		sem_up(&items);
		return;
	}
	if (mode == 3) {
		pthread_mutex_lock(&pm);
		while (qcount == QSIZE) pthread_cond_wait(&pnotfull, &pm);
		q[qtail] = x; qtail = (qtail + 1) % QSIZE; qcount++;
		pthread_cond_signal(&pnotempty);
		pthread_mutex_unlock(&pm);
		return;
	}
	lock(&m);
	if (mode == 1) { if (qcount == QSIZE) cond_wait(&notfull, &m); }
	else while (qcount == QSIZE) cond_wait(&notfull, &m);
	q[qtail] = x; qtail = (qtail + 1) % QSIZE; qcount++;
	cond_signal(&notempty);
	unlock(&m);
}

static long get(void)
{
	long x;
	if (mode == 2) {
		sem_down(&items);
		lock(&m); x = q[qhead]; qhead = (qhead + 1) % QSIZE; qcount--; unlock(&m);
		sem_up(&slots);
		return x;
	}
	if (mode == 3) {
		pthread_mutex_lock(&pm);
		while (qcount == 0) pthread_cond_wait(&pnotempty, &pm);
		x = q[qhead]; qhead = (qhead + 1) % QSIZE; qcount--;
		pthread_cond_signal(&pnotfull);
		pthread_mutex_unlock(&pm);
		return x;
	}
	lock(&m);
	if (mode == 1) { if (qcount == 0) cond_wait(&notempty, &m); }
	else while (qcount == 0) cond_wait(&notempty, &m);
	if (qcount <= 0) underflows++;		/* only possible with "if" */
	x = q[qhead]; qhead = (qhead + 1) % QSIZE; qcount--;
	cond_signal(&notfull);
	unlock(&m);
	return x;
}

static int nprod, ncons;
static _Atomic long total;

static void *producer(void *arg)
{
	long id = (long)arg;
	for (long i = 1; i <= ITEMS; i++)
		put(id * ITEMS + i);
	return NULL;
}
static void *consumer(void *arg)
{
	long n = (long)arg, sum = 0;
	for (long i = 0; i < n; i++)
		sum += get();
	total += sum;
	return NULL;
}

int main(int argc, char **argv)
{
	const char *names[] = { "cond", "cond_if", "sem", "pthread" };
	mode = -1;
	for (int i = 0; i < 4; i++)
		if (argc > 1 && !strcmp(argv[1], names[i])) mode = i;
	if (mode < 0) { fprintf(stderr, "usage: %s cond|cond_if|sem|pthread [producers] [consumers]\n", argv[0]); return 2; }
	nprod = argc > 2 ? atoi(argv[2]) : 3;
	ncons = argc > 3 ? atoi(argv[3]) : 3;
	long all = (long)nprod * ITEMS;
	if (all % ncons) { fprintf(stderr, "consumers must divide %ld\n", all); return 2; }

	pthread_t t[64];
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	for (long i = 0; i < nprod; i++) pthread_create(&t[i], NULL, producer, (void *)i);
	for (long i = 0; i < ncons; i++) pthread_create(&t[nprod + i], NULL, consumer, (void *)(all / ncons));
	for (int i = 0; i < nprod + ncons; i++) pthread_join(t[i], NULL);
	clock_gettime(CLOCK_MONOTONIC, &b);

	long expect = 0;				/* sum of id*ITEMS + i over all items */
	for (long id = 0; id < nprod; id++)
		expect += id * ITEMS * ITEMS + (long)ITEMS * (ITEMS + 1) / 2;
	double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
	printf("%-7s %dP/%dC: %ld items in %.3f s (%.0f ns/item), sum %s, underflows %ld, futex calls %ld\n",
	       names[mode], nprod, ncons, all, s, s / all * 1e9, total == expect ? "correct" : "WRONG",
	       (long)underflows, (long)nsys);
	return total != expect;
}
