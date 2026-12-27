/* prioinv.c: priority inversion on one CPU, with and without priority inheritance.
 *
 *   low  (FIFO 10) takes the lock and needs 40 ms of CPU to finish with it
 *   high (FIFO 30) wakes 10 ms later and wants the lock
 *   med  (FIFO 20) wakes 20 ms later and computes for 300 ms, never touching the lock
 *
 * usage: prioinv [pi]
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t lock;
static double t0;

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static double ms(void) { return (now() - t0) * 1e3; }
static void sleep_until(double at_ms) { while (ms() < at_ms) usleep(200); }

static void compute(double cpu_ms)           /* burn CPU time, not wall time */
{
	struct timespec t; double start, x;
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); start = t.tv_sec * 1e3 + t.tv_nsec / 1e6;
	do { clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); x = t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
	while (x - start < cpu_ms);
}

static void *low(void *a)
{
	pthread_mutex_lock(&lock);
	printf("%6.1f ms  low  takes the lock\n", ms());
	compute(40);
	printf("%6.1f ms  low  releases the lock\n", ms());
	pthread_mutex_unlock(&lock);
	return NULL;
}

static void *high(void *a)
{
	sleep_until(10);
	double asked = ms();
	printf("%6.1f ms  high wants the lock\n", asked);
	pthread_mutex_lock(&lock);
	printf("%6.1f ms  high gets the lock after waiting %.1f ms\n", ms(), ms() - asked);
	pthread_mutex_unlock(&lock);
	return NULL;
}

static void *med(void *a)
{
	sleep_until(20);
	printf("%6.1f ms  med  starts 300 ms of computing\n", ms());
	compute(300);
	printf("%6.1f ms  med  done\n", ms());
	return NULL;
}

static pthread_t spawn(void *(*fn)(void *), int prio)
{
	pthread_attr_t at; struct sched_param sp = { .sched_priority = prio }; pthread_t t;
	pthread_attr_init(&at);
	pthread_attr_setinheritsched(&at, PTHREAD_EXPLICIT_SCHED);
	pthread_attr_setschedpolicy(&at, SCHED_FIFO);
	pthread_attr_setschedparam(&at, &sp);
	if (pthread_create(&t, &at, fn, NULL)) { perror("pthread_create (need root)"); _exit(1); }
	return t;
}

int main(int argc, char **argv)
{
	int pi = argc > 1 && !strcmp(argv[1], "pi");
	cpu_set_t one; CPU_ZERO(&one); CPU_SET(1, &one);
	sched_setaffinity(0, sizeof one, &one);          /* threads inherit: all on CPU 1 */

	pthread_mutexattr_t ma; pthread_mutexattr_init(&ma);
	if (pi) pthread_mutexattr_setprotocol(&ma, PTHREAD_PRIO_INHERIT);
	pthread_mutex_init(&lock, &ma);
	printf("--- %s\n", pi ? "PTHREAD_PRIO_INHERIT mutex" : "plain mutex");

	struct sched_param sp = { .sched_priority = 40 };  /* main outranks all three */
	sched_setscheduler(0, SCHED_FIFO, &sp);
	t0 = now();
	pthread_t l = spawn(low, 10);
	usleep(1000);                                     /* let low take the lock first */
	pthread_t h = spawn(high, 30), m = spawn(med, 20);
	pthread_join(h, NULL); pthread_join(m, NULL); pthread_join(l, NULL);
	return 0;
}
