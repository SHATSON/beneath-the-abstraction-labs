/* rcucfg.c - readers look up a shared configuration object while one writer keeps
 * replacing it. Protection: userspace RCU (liburcu, "memb" flavour), a read-write lock,
 * or RCU without waiting for a grace period before freeing (a planted bug).
 * Usage: ./rcucfg rcu|rwlock|rcu_nowait READERS SECONDS [WRITER_PAUSE_US] */
#define _LGPL_SOURCE			/* inline the fast paths of rcu_read_lock/unlock */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <urcu/urcu-memb.h>

#define WORDS 16
struct config { long version; long field[WORDS]; };	/* every field == version */

static struct config *cfg;		/* rcu: published with rcu_assign_pointer */
static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
static int mode;			/* 0 rcu, 1 rwlock, 2 rcu_nowait */
static atomic_int stop;
struct rstat { long reads, torn; char pad[48]; };

static struct config *make(long v)
{
	struct config *c = malloc(sizeof *c);
	c->version = v;
	for (int i = 0; i < WORDS; i++) c->field[i] = v;
	return c;
}

static int consistent(const struct config *c)
{
	for (int i = 0; i < WORDS; i++)
		if (c->field[i] != c->version) return 0;
	return 1;
}

static void *reader(void *arg)
{
	struct rstat *st = arg;
	urcu_memb_register_thread();
	while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
		int ok;
		if (mode == 1) {
			pthread_rwlock_rdlock(&rw);
			ok = consistent(cfg);
			pthread_rwlock_unlock(&rw);
		} else {
			urcu_memb_read_lock();
			struct config *c = rcu_dereference(cfg);
			ok = consistent(c);
			urcu_memb_read_unlock();
		}
		st->reads++;
		st->torn += !ok;
	}
	urcu_memb_unregister_thread();
	return NULL;
}

int main(int argc, char **argv)
{
	const char *names[] = { "rcu", "rwlock", "rcu_nowait" };
	mode = -1;
	for (int i = 0; i < 3; i++)
		if (argc > 1 && !strcmp(argv[1], names[i])) mode = i;
	if (mode < 0) { fprintf(stderr, "usage: %s rcu|rwlock|rcu_nowait READERS SECONDS\n", argv[0]); return 2; }
	int nr = argc > 2 ? atoi(argv[2]) : 2;
	double secs = argc > 3 ? atof(argv[3]) : 1;
	int pause_us = argc > 4 ? atoi(argv[4]) : 0;	/* 0: the writer never rests */
	cfg = make(1);
	pthread_t t[16];
	struct rstat st[16] = { 0 };
	for (int i = 0; i < nr; i++) pthread_create(&t[i], NULL, reader, &st[i]);

	/* the writer: replace the configuration as fast as possible */
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	long updates = 0;
	double wait_total = 0, wait_max = 0;
	for (long v = 2;; v++) {
		clock_gettime(CLOCK_MONOTONIC, &b);
		if (b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9 > secs) break;
		if (mode == 1) {		/* update in place under the write lock */
			pthread_rwlock_wrlock(&rw);
			cfg->version = v;
			for (int i = 0; i < WORDS; i++) cfg->field[i] = v;
			pthread_rwlock_unlock(&rw);
		} else {			/* copy, publish, wait for readers, free */
			struct config *old = cfg, *new = make(v);
			rcu_assign_pointer(cfg, new);
			if (mode == 0) {
				struct timespec s0, s1;
				clock_gettime(CLOCK_MONOTONIC, &s0);
				urcu_memb_synchronize_rcu();	/* every pre-existing reader has finished */
				clock_gettime(CLOCK_MONOTONIC, &s1);
				double w = s1.tv_sec - s0.tv_sec + (s1.tv_nsec - s0.tv_nsec) / 1e9;
				wait_total += w;
				if (w > wait_max) wait_max = w;
			}
			free(old);		/* rcu_nowait frees while readers may still hold it */
		}
		updates++;
		if (pause_us) usleep(pause_us);
	}
	atomic_store(&stop, 1);
	long reads = 0, torn = 0;
	for (int i = 0; i < nr; i++) {
		pthread_join(t[i], NULL);
		reads += st[i].reads;
		torn += st[i].torn;
	}
	printf("%-10s %d readers, pause %4d us: %6.2f M reads/s, %ld torn, %ld updates", names[mode], nr, pause_us,
	       reads / secs / 1e6, torn, updates);
	if (mode == 0)
		printf(", synchronize_rcu mean %.1f us max %.1f us", wait_total / updates * 1e6, wait_max * 1e6);
	printf("\n");
	return torn != 0;
}
