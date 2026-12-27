/* demo.c: exercise and measure uthread */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <ucontext.h>
#include <stdint.h>
#include "uthread.h"

void uswitch(void **save, void *to);
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

/* 1: who runs where */
static void chatty(void *arg)
{
	for (int i = 0; i < 3; i++) {
		printf("uthread %ld step %d on worker %d\n", (long)arg, i, uth_self_worker());
		double t = now(); while (now() - t < 0.002) ;   /* 2 ms of work */
		uth_yield();
	}
}

/* 2: raw switch cost, uswitch versus swapcontext */
#define N 2000000
static void *main_sp, *other_sp;
static void bouncer(void) { for (;;) uswitch(&other_sp, main_sp); }
static ucontext_t uc_main, uc_other;
static void uc_bouncer(void) { for (;;) swapcontext(&uc_other, &uc_main); }

/* 3: many threads */
static long counter;
static void yielder(void *arg) { for (int i = 0; i < 10; i++) { __atomic_add_fetch(&counter, 1, __ATOMIC_RELAXED); uth_yield(); } }

/* 4: a blocking system call */
static volatile int sleeping_done;
static long spins;
static void sleeper(void *arg) { usleep(200000); sleeping_done = 1; }
static void spinner(void *arg) { while (!sleeping_done) { spins++; uth_yield(); } }

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	puts("== 1: four user threads on two kernel threads");
	for (long i = 0; i < 4; i++) uth_create(chatty, (void *)i);
	uth_run(2);

	puts("== 2: cost of one switch");
	char *stack = malloc(65536);
	void **sp = (void **)(((uintptr_t)stack + 65536) & ~(uintptr_t)15);
	*--sp = 0; *--sp = (void *)bouncer; for (int i = 0; i < 6; i++) *--sp = 0;
	other_sp = sp;
	double t0 = now();
	for (int i = 0; i < N; i++) uswitch(&main_sp, other_sp);
	printf("uswitch:     %5.1f ns per switch\n", (now() - t0) / (2.0 * N) * 1e9);
	getcontext(&uc_other);
	uc_other.uc_stack.ss_sp = malloc(65536); uc_other.uc_stack.ss_size = 65536;
	makecontext(&uc_other, uc_bouncer, 0);
	t0 = now();
	for (int i = 0; i < N; i++) swapcontext(&uc_main, &uc_other);
	printf("swapcontext: %5.1f ns per switch\n", (now() - t0) / (2.0 * N) * 1e9);

	puts("== 3: 100000 user threads, 10 yields each");
	for (int w = 1; w <= 2; w++) {
		counter = 0;
		t0 = now();
		for (int i = 0; i < 100000; i++) uth_create(yielder, NULL);
		uth_run(w);
		printf("%d worker(s): %ld yields in %.3f s\n", w, counter, now() - t0);
	}

	puts("== 4: one user thread calls usleep(200 ms)");
	for (int w = 1; w <= 2; w++) {
		sleeping_done = 0; spins = 0;
		uth_create(sleeper, NULL); uth_create(spinner, NULL);
		t0 = now();
		uth_run(w);
		printf("%d worker(s): spinner yielded %ld times while the sleeper slept (%.3f s)\n", w, spins, now() - t0);
	}
	return 0;
}
