#define _GNU_SOURCE
/* ring.c - a single-producer, single-consumer ring buffer in POSIX shared memory.
 * Run "./ring cons" and "./ring prod" as two separate processes, in either order.
 * Waiting uses futexes on the head and tail counters (more on futexes in Lab 7). */
#include <fcntl.h>
#include <linux/futex.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define NAME	"/lab06_ring"
#define NSLOTS	16			/* power of two */
#define SLOT	65536
#define TOTAL	(1L << 30)

struct ring {
	_Atomic uint32_t head;		/* slots produced; written only by the producer */
	char pad1[60];			/* keep head and tail on separate cache lines */
	_Atomic uint32_t tail;		/* slots consumed; written only by the consumer */
	char pad2[60];
	_Atomic uint32_t cons_waiting, prod_waiting;
	char data[NSLOTS][SLOT];
};

static long futex(_Atomic uint32_t *addr, int op, uint32_t val)
{	/* not FUTEX_PRIVATE_FLAG: the word is shared between processes */
	return syscall(SYS_futex, addr, op, val, NULL, NULL, 0);
}

static unsigned long waits, wakes;

/* sleep until *word != seen; the flag tells the other side to wake us */
static void wait_change(_Atomic uint32_t *word, uint32_t seen, _Atomic uint32_t *flag)
{
	atomic_store(flag, 1);			/* seq_cst: ordered before the re-check */
	if (atomic_load(word) == seen) {
		waits++;
		futex(word, FUTEX_WAIT, seen);	/* returns at once if *word already changed */
	}
	atomic_store(flag, 0);
}

static void publish(_Atomic uint32_t *word, uint32_t val, _Atomic uint32_t *flag)
{
	atomic_store(word, val);		/* seq_cst: ordered before the flag check */
	if (atomic_load(flag)) {
		wakes++;
		futex(word, FUTEX_WAKE, 1);
	}
}

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
	int prod = argc > 1 && !strcmp(argv[1], "prod");
	int fd = shm_open(NAME, O_RDWR | O_CREAT, 0600);
	if (fd < 0) { perror("shm_open"); return 1; }
	if (ftruncate(fd, sizeof(struct ring))) { perror("ftruncate"); return 1; }
	struct ring *r = mmap(NULL, sizeof *r, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (r == MAP_FAILED) { perror("mmap"); return 1; }
	close(fd);				/* the mapping keeps the object alive */
	/* a new object is all zeros: head == tail == 0 is already a valid empty ring */

	static char buf[SLOT];
	uint64_t sum = 0;
	double t0 = 0;
	for (uint32_t i = 0; i < TOTAL / SLOT; i++) {
		if (prod) {
			uint32_t tail;
			while (i - (tail = atomic_load_explicit(&r->tail, memory_order_acquire)) == NSLOTS)
				wait_change(&r->tail, tail, &r->prod_waiting);	/* full */
			char *slot = r->data[i % NSLOTS];
			memset(slot, (char)i, SLOT);
			memcpy(slot, &i, sizeof i);		/* sequence number at the front */
			sum += i;
			if (i == 0) t0 = now();
			publish(&r->head, i + 1, &r->cons_waiting);
		} else {
			uint32_t head;
			while ((head = atomic_load_explicit(&r->head, memory_order_acquire)) == i)
				wait_change(&r->head, head, &r->cons_waiting);	/* empty */
			memcpy(buf, r->data[i % NSLOTS], SLOT);
			uint32_t seq;
			memcpy(&seq, buf, sizeof seq);
			if (seq != i || buf[SLOT - 1] != (char)i) {
				fprintf(stderr, "slot %u: got sequence %u, last byte %d\n", i, seq, buf[SLOT - 1]);
				return 1;
			}
			sum += seq;
			if (i == 0) t0 = now();	/* start the clock when data starts flowing */
			publish(&r->tail, i + 1, &r->prod_waiting);
		}
	}
	double t = now() - t0;
	printf("%s: %ld MiB in %.2f s = %.2f GB/s, checksum %lu, futex waits %lu, wakes %lu\n",
	       prod ? "producer" : "consumer", TOTAL >> 20, t, TOTAL / t / 1e9,
	       (unsigned long)sum, waits, wakes);
	if (!prod)
		shm_unlink(NAME);		/* the consumer finishes last; remove the name */
	return 0;
}
