/* msg.c - publish a message from one thread to another through a flag.
 * Usage: ./msg relaxed|relacq [rounds]
 * The message itself is ordinary (non-atomic) memory; only the flag is atomic. */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct msg { long seq; long payload[7]; };	/* payload[i] = seq * (i + 1) */
static struct msg box;
static atomic_long ready;			/* sequence number of the published message */
static atomic_long taken;			/* last sequence number consumed */
static long rounds = 1000000;
static memory_order pub, sub;			/* the orders under test */

static void *producer(void *arg)
{
	(void)arg;
	for (long s = 1; s <= rounds; s++) {
		while (atomic_load_explicit(&taken, memory_order_acquire) != s - 1)
			;				/* wait until the box is free */
		box.seq = s;				/* fill the message ... */
		for (int i = 0; i < 7; i++)
			box.payload[i] = s * (i + 1);
		atomic_store_explicit(&ready, s, pub);	/* ... then publish it */
	}
	return NULL;
}

int main(int argc, char **argv)
{
	int relaxed = argc > 1 && !strcmp(argv[1], "relaxed");
	pub = relaxed ? memory_order_relaxed : memory_order_release;
	sub = relaxed ? memory_order_relaxed : memory_order_acquire;
	if (argc > 2) rounds = atol(argv[2]);
	pthread_t t;
	pthread_create(&t, NULL, producer, NULL);
	long bad = 0;
	for (long s = 1; s <= rounds; s++) {
		while (atomic_load_explicit(&ready, sub) != s)
			;				/* wait for message s */
		int ok = box.seq == s;
		for (int i = 0; i < 7; i++)
			ok &= box.payload[i] == s * (i + 1);
		bad += !ok;
		atomic_store_explicit(&taken, s, memory_order_release);
	}
	pthread_join(t, NULL);
	printf("%s: %ld messages, %ld torn or stale\n", relaxed ? "relaxed" : "release/acquire", rounds, bad);
	return bad != 0;
}
