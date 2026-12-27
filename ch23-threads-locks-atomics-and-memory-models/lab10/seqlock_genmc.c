/* seqlock_genmc.c - check seqlock.h exhaustively: one writer making two writes,
 * two readers each making one read attempt. A retry loop would be unbounded, so each reader
 * calls seq_read_try once and checks the snapshot only if the attempt succeeded.
 * Compile with -DWORDS=2 to keep the state space small. */
#include <assert.h>
#include <pthread.h>
#include "seqlock.h"

static struct seqlock sl;

static void *writer(void *arg)
{
	(void)arg;
	long v[WORDS];
	for (long n = 1; n <= 2; n++) {
		for (int i = 0; i < WORDS; i++) v[i] = n;
		seq_write(&sl, v);
	}
	return NULL;
}

static void *reader(void *arg)
{
	(void)arg;
	long v[WORDS];
	if (!seq_read_try(&sl, v))
		return NULL;			/* interfered with: a real reader would retry */
	for (int i = 1; i < WORDS; i++)
		assert(v[i] == v[0]);		/* never a torn snapshot */
	return NULL;
}

int main(void)
{
	pthread_t w, r1, r2;
	pthread_create(&w, NULL, writer, NULL);
	pthread_create(&r1, NULL, reader, NULL);
	pthread_create(&r2, NULL, reader, NULL);
	pthread_join(w, NULL);
	pthread_join(r1, NULL);
	pthread_join(r2, NULL);
	return 0;
}
