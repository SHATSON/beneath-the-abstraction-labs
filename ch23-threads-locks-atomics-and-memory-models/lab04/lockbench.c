#define _GNU_SOURCE
/* lockbench.c - throughput of a shared table protected by a mutex, a spinlock or a
 * read-write lock, for a given number of threads and percentage of reads.
 * Usage: ./lockbench mutex|spin|rw|rw_wpref THREADS READ_PERCENT
 * Each operation reads (sums) or writes (increments) all SLOTS entries of a table
 * (32 by default; set SLOTS in the environment for longer critical sections). */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAXSLOTS 65536
#define SECONDS 0.5

static long table[MAXSLOTS];
static int SLOTS = 32;			/* table size; env SLOTS overrides */
static int kind, readpct;
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_spinlock_t spin;
static pthread_rwlock_t rw;
static atomic_int stop;

struct stats { long reads, writes; double max_wwait; char pad[64]; };

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

static void lock(int write)
{
	switch (kind) {
	case 0: pthread_mutex_lock(&mtx); break;
	case 1: pthread_spin_lock(&spin); break;
	default: if (write) pthread_rwlock_wrlock(&rw); else pthread_rwlock_rdlock(&rw);
	}
}
static void unlock(void)
{
	switch (kind) {
	case 0: pthread_mutex_unlock(&mtx); break;
	case 1: pthread_spin_unlock(&spin); break;
	default: pthread_rwlock_unlock(&rw);
	}
}

static void *worker(void *arg)
{
	struct stats *st = arg;
	unsigned seed = (unsigned)(long)st;
	long sink = 0;
	while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
		int write = (int)(rand_r(&seed) % 100) >= readpct;
		double t0 = write ? now() : 0;
		lock(write);
		if (write) {
			double w = now() - t0;
			if (w > st->max_wwait) st->max_wwait = w;
			for (int i = 0; i < SLOTS; i++) table[i]++;
			st->writes++;
		} else {
			for (int i = 0; i < SLOTS; i++) sink += table[i];
			st->reads++;
		}
		unlock();
	}
	return (void *)sink;
}

int main(int argc, char **argv)
{
	const char *names[] = { "mutex", "spin", "rw", "rw_wpref" };
	if (argc < 4) { fprintf(stderr, "usage: %s mutex|spin|rw|rw_wpref THREADS READ%%\n", argv[0]); return 2; }
	kind = -1;
	for (int i = 0; i < 4; i++)
		if (!strcmp(argv[1], names[i])) kind = i;
	if (getenv("SLOTS")) SLOTS = atoi(getenv("SLOTS"));
	if (SLOTS < 1 || SLOTS > MAXSLOTS) return 2;
	int nt = atoi(argv[2]);
	readpct = atoi(argv[3]);
	pthread_spin_init(&spin, PTHREAD_PROCESS_PRIVATE);
	pthread_rwlockattr_t ra;
	pthread_rwlockattr_init(&ra);
	if (kind == 3)		/* glibc: let waiting writers block new readers */
		pthread_rwlockattr_setkind_np(&ra, PTHREAD_RWLOCK_PREFER_WRITER_NONRECURSIVE_NP);
	pthread_rwlock_init(&rw, &ra);

	pthread_t t[64];
	struct stats st[64];
	memset(st, 0, sizeof st);
	for (long i = 0; i < nt; i++)
		pthread_create(&t[i], NULL, worker, &st[i]);
	usleep(SECONDS * 1e6);
	atomic_store(&stop, 1);
	long r = 0, w = 0;
	double maxw = 0;
	for (int i = 0; i < nt; i++) {
		pthread_join(t[i], NULL);
		r += st[i].reads;
		w += st[i].writes;
		if (st[i].max_wwait > maxw) maxw = st[i].max_wwait;
	}
	/* every write incremented every slot once */
	int ok = 1;
	for (int i = 0; i < SLOTS; i++) ok &= table[i] == w;
	printf("%-8s %2d threads %3d%% reads, %5d slots: %6.2f Mops/s (reads %ld, writes %ld), worst write wait %7.3f ms, %s\n",
	       names[kind], nt, readpct, SLOTS, (r + w) / SECONDS / 1e6, r, w, maxw * 1e3, ok ? "consistent" : "CORRUPT");
	return !ok;
}
