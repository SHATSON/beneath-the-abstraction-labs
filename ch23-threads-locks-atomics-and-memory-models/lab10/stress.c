/* stress.c - one writer, several readers; every snapshot must be internally consistent.
 * The writer stores the same value v into all WORDS words; a reader that sees two
 * different values in one snapshot has read a torn (half-updated) state. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "seqlock.h"

static struct seqlock sl;
static atomic_int stop;
static long gap;				/* pause instructions between writes */
struct rstat { long reads, torn, retries, backwards; char pad[32]; };

static void *writer(void *arg)
{
	long *writes = arg, v[WORDS];
	for (long n = 1; !atomic_load_explicit(&stop, memory_order_relaxed); n++) {
		for (int i = 0; i < WORDS; i++) v[i] = n;
		seq_write(&sl, v);
		*writes = n;
		for (long k = 0; k < gap; k++)
			__builtin_ia32_pause();
	}
	return NULL;
}

static void *reader(void *arg)
{
	struct rstat *st = arg;
	long v[WORDS], last = 0;
	while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
		st->retries += seq_read(&sl, v);
		st->reads++;
		for (int i = 1; i < WORDS; i++)
			if (v[i] != v[0]) { st->torn++; break; }
		if (v[0] < last) st->backwards++;	/* snapshots must never go back in time */
		last = v[0];
	}
	return NULL;
}

int main(int argc, char **argv)
{
	int nr = argc > 1 ? atoi(argv[1]) : 2;
	double secs = argc > 2 ? atof(argv[2]) : 2.0;
	gap = argc > 3 ? atol(argv[3]) : 0;
	pthread_t w, r[16];
	long writes = 0;
	struct rstat st[16] = { 0 };
	pthread_create(&w, NULL, writer, &writes);
	for (int i = 0; i < nr; i++)
		pthread_create(&r[i], NULL, reader, &st[i]);
	struct timespec ts = { (time_t)secs, (long)((secs - (long)secs) * 1e9) };
	nanosleep(&ts, NULL);
	atomic_store(&stop, 1);
	pthread_join(w, NULL);
	long reads = 0, torn = 0, retries = 0, back = 0;
	for (int i = 0; i < nr; i++) {
		pthread_join(r[i], NULL);
		reads += st[i].reads; torn += st[i].torn; retries += st[i].retries; back += st[i].backwards;
	}
	printf("%d readers, %.1f s, gap %ld: %ld writes, %ld reads, %ld retries, %ld torn, %ld went backwards\n",
	       nr, secs, gap, writes, reads, retries, torn, back);
	return torn != 0 || back != 0;
}
