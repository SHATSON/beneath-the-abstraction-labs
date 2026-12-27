/* keymodel.c - musl 1.1.21's key allocator, extracted so ThreadSanitizer can see it
 * (TSan needs glibc; it cannot run a static musl binary). -DFIXED moves the read of
 * next_key inside the lock, as musl commit 59f88d76 did. */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>

#define KEYS_MAX 128
static void (*keys[KEYS_MAX])(void *);
static pthread_rwlock_t key_lock = PTHREAD_RWLOCK_INITIALIZER;
static unsigned next_key;
static void nodtor(void *p) { (void)p; }

static int key_create(unsigned *k)
{
#ifndef FIXED
	unsigned j = next_key;			/* read outside the lock: the bug */
#endif
	pthread_rwlock_wrlock(&key_lock);
#ifdef FIXED
	unsigned j = next_key;
#endif
	do {
		if (!keys[j]) {
			keys[next_key = *k = j] = nodtor;
			pthread_rwlock_unlock(&key_lock);
			return 0;
		}
	} while ((j = (j + 1) % KEYS_MAX) != next_key);
	pthread_rwlock_unlock(&key_lock);
	return EAGAIN;
}

static void key_delete(unsigned k)
{
	pthread_rwlock_wrlock(&key_lock);
	keys[k] = 0;
	pthread_rwlock_unlock(&key_lock);
}

static long fails[4];
static void *worker(void *arg)
{
	long me = (long)arg;
	unsigned k[8];
	for (int r = 0; r < 20000; r++) {
		int n = 0;
		for (int i = 0; i < 8; i++)
			if (key_create(&k[n]) == 0) n++; else fails[me]++;
		for (int i = 0; i < n; i++)
			key_delete(k[i]);
	}
	return NULL;
}

int main(void)
{
	pthread_t t[4];
	for (long i = 0; i < 4; i++) pthread_create(&t[i], NULL, worker, (void *)i);
	long f = 0;
	for (int i = 0; i < 4; i++) { pthread_join(t[i], NULL); f += fails[i]; }
	printf("%s: %ld spurious EAGAIN\n",
#ifdef FIXED
	       "fixed",
#else
	       "1.1.21",
#endif
	       f);
	return 0;
}
