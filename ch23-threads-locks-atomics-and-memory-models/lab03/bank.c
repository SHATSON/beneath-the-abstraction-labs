/* bank.c - threads move money between accounts, each transfer locking both accounts.
 * Usage: ./bank naive|ordered [transfers per thread]
 * naive locks "from" then "to", and can deadlock; ordered locks the lower id first. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NACC 4
#define NT 4

struct account {
	int id;
	long balance;
	pthread_mutex_t lock;
};
static struct account acc[NACC];
static long ntransfers = 1000000;
static int ordered;

static void transfer(struct account *from, struct account *to, long amount)
{
	struct account *first = from, *second = to;
	if (ordered && to->id < from->id) {	/* a global order: lower id first */
		first = to;
		second = from;
	}
	pthread_mutex_lock(&first->lock);
	pthread_mutex_lock(&second->lock);
	from->balance -= amount;
	to->balance += amount;
	pthread_mutex_unlock(&second->lock);
	pthread_mutex_unlock(&first->lock);
}

static void *worker(void *arg)
{
	unsigned seed = (unsigned)(long)arg;
	for (long i = 0; i < ntransfers; i++) {
		int a = rand_r(&seed) % NACC, b = rand_r(&seed) % NACC;
		if (a != b)
			transfer(&acc[a], &acc[b], rand_r(&seed) % 100);
	}
	return NULL;
}

int main(int argc, char **argv)
{
	if (argc < 2) { fprintf(stderr, "usage: %s naive|ordered [n]\n", argv[0]); return 2; }
	ordered = !strcmp(argv[1], "ordered");
	if (argc > 2) ntransfers = atol(argv[2]);
	for (int i = 0; i < NACC; i++) {
		acc[i] = (struct account){ .id = i, .balance = 1000 };
		pthread_mutex_init(&acc[i].lock, NULL);
	}
	pthread_t t[NT];
	for (long i = 0; i < NT; i++)
		pthread_create(&t[i], NULL, worker, (void *)(i + 1));
	for (int i = 0; i < NT; i++)
		pthread_join(t[i], NULL);
	long total = 0;
	for (int i = 0; i < NACC; i++)
		total += acc[i].balance;
	printf("%s: %ld transfers per thread done, total balance %ld (expected %d)\n",
	       argv[1], ntransfers, total, NACC * 1000);
	return total != NACC * 1000;
}
