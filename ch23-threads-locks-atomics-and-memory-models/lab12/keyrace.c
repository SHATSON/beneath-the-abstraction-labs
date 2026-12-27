/* keyrace.c - threads concurrently create and delete thread-specific-data keys.
 * At most THREADS * HELD keys exist at once, far below PTHREAD_KEYS_MAX, so
 * pthread_key_create should never fail with EAGAIN. */
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#define THREADS 4
#define HELD 8				/* keys each thread holds at a time */
#define ROUNDS 200000

static long failures[THREADS];

static void *worker(void *arg)
{
	long me = (long)arg;
	pthread_key_t k[HELD];
	for (long r = 0; r < ROUNDS; r++) {
		int n = 0;
		for (int i = 0; i < HELD; i++) {
			int e = pthread_key_create(&k[n], NULL);
			if (e == 0) n++;
			else if (e == EAGAIN) failures[me]++;
		}
		for (int i = 0; i < n; i++)
			pthread_key_delete(k[i]);
	}
	return NULL;
}

int main(void)
{
	pthread_t t[THREADS];
	for (long i = 0; i < THREADS; i++)
		pthread_create(&t[i], NULL, worker, (void *)i);
	long total = 0;
	for (int i = 0; i < THREADS; i++) {
		pthread_join(t[i], NULL);
		total += failures[i];
	}
	printf("PTHREAD_KEYS_MAX %d, at most %d keys in use: %ld of %d creates failed with EAGAIN\n",
	       PTHREAD_KEYS_MAX, THREADS * HELD, total, THREADS * HELD * ROUNDS);
	return total != 0;
}
