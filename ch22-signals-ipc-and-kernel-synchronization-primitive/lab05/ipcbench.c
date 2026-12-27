#define _GNU_SOURCE
/* ipcbench.c - round-trip latency and one-way throughput of four IPC mechanisms
 * between two processes: pipe, Unix socket, POSIX message queue, shared memory.
 * Usage: ./ipcbench lat|bw  pipe|sock|mq|shm  [pin] */
#include <fcntl.h>
#include <mqueue.h>
#include <sched.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define TOTAL	(1L << 30)		/* bytes for the throughput test */
#define CHUNK	65536			/* bytes per write (mq: 8192, its limit) */

static int ROUNDS = 200000;		/* latency round trips; env ROUNDS overrides */

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

static void pin(int cpu)
{
	cpu_set_t s;
	CPU_ZERO(&s);
	CPU_SET(cpu, &s);
	sched_setaffinity(0, sizeof s, &s);
}

/* A channel is a pair of one-way paths: a->b and b->a. */
struct chan {
	int kind;			/* 0 pipe, 1 sock, 2 mq, 3 shm */
	int ab[2], ba[2];		/* pipe fds, or socketpair in ab */
	mqd_t mab, mba;
	struct shm *s;
};
struct shm {				/* lives in a MAP_SHARED mapping */
	_Atomic int turn;		/* latency: whose turn, spin-waited */
	sem_t full, empty;		/* throughput: process-shared semaphores */
	size_t len;
	char buf[CHUNK];
};

static void xsend(struct chan *c, int side, const char *p, size_t n)
{
	switch (c->kind) {
	case 0: if (write(side ? c->ba[1] : c->ab[1], p, n) != (ssize_t)n) exit(1); break;
	case 1: if (write(c->ab[side], p, n) != (ssize_t)n) exit(1); break;
	case 2: if (mq_send(side ? c->mba : c->mab, p, n, 0)) { perror("mq_send"); exit(1); } break;
	}
}
static size_t xrecv(struct chan *c, int side, char *p, size_t n)
{
	ssize_t r = 0;
	switch (c->kind) {
	case 0: r = read(side ? c->ab[0] : c->ba[0], p, n); break;
	case 1: r = read(c->ab[side], p, n); break;
	case 2: r = mq_receive(side ? c->mab : c->mba, p, 8192, NULL); break;
	}
	if (r <= 0) { perror("recv"); exit(1); }
	return r;
}

int main(int argc, char **argv)
{
	if (argc < 3) { fprintf(stderr, "usage: %s lat|bw pipe|sock|mq|shm [pin]\n", argv[0]); return 2; }
	if (getenv("ROUNDS")) ROUNDS = atoi(getenv("ROUNDS"));
	int bw = !strcmp(argv[1], "bw");
	const char *names[] = { "pipe", "sock", "mq", "shm" };
	struct chan c = { .kind = -1 };
	for (int i = 0; i < 4; i++)
		if (!strcmp(argv[2], names[i])) c.kind = i;
	int pinned = argc > 3;

	if (c.kind == 0 && (pipe(c.ab) || pipe(c.ba))) return 1;
	if (c.kind == 0 && getenv("PIPESZ"))	/* e.g. PIPESZ=1048576 */
		printf("pipe buffer: %d bytes\n", fcntl(c.ab[1], F_SETPIPE_SZ, atoi(getenv("PIPESZ"))));
	if (c.kind == 1 && socketpair(AF_UNIX, SOCK_STREAM, 0, c.ab)) return 1;
	if (c.kind == 2) {
		struct mq_attr a = { .mq_maxmsg = 10, .mq_msgsize = 8192 };
		mq_unlink("/bench_ab"); mq_unlink("/bench_ba");
		c.mab = mq_open("/bench_ab", O_CREAT | O_RDWR, 0600, &a);
		c.mba = mq_open("/bench_ba", O_CREAT | O_RDWR, 0600, &a);
		if (c.mab < 0 || c.mba < 0) { perror("mq_open"); return 1; }
	}
	if (c.kind == 3) {
		c.s = mmap(NULL, sizeof *c.s, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
		sem_init(&c.s->full, 1, 0);
		sem_init(&c.s->empty, 1, 1);
	}
	size_t chunk = c.kind == 2 ? 8192 : CHUNK;
	char *buf = malloc(CHUNK);
	memset(buf, 'x', CHUNK);

	pid_t pid = fork();
	int side = pid == 0;			/* 0 = a (parent), 1 = b (child) */
	if (pinned) pin(side);
	double t0 = now();
	if (!bw) {				/* ---- latency: ping-pong of one byte ---- */
		for (int i = 0; i < ROUNDS; i++) {
			if (c.kind == 3) {	/* spin on a shared word */
				while (atomic_load_explicit(&c.s->turn, memory_order_acquire) != side)
					;
				atomic_store_explicit(&c.s->turn, !side, memory_order_release);
			} else if (side == 0) {
				xsend(&c, 0, buf, 1);
				xrecv(&c, 0, buf, 1);
			} else {
				xrecv(&c, 1, buf, 1);
				xsend(&c, 1, buf, 1);
			}
		}
	} else {				/* ---- throughput: a sends TOTAL bytes to b ---- */
		for (long done = 0; done < TOTAL; ) {
			if (c.kind == 3) {
				if (side == 0) {
					sem_wait(&c.s->empty);
					memcpy(c.s->buf, buf, chunk);
					c.s->len = chunk;
					sem_post(&c.s->full);
					done += chunk;
				} else {
					sem_wait(&c.s->full);
					memcpy(buf, c.s->buf, c.s->len);
					done += c.s->len;
					sem_post(&c.s->empty);
				}
			} else if (side == 0) {
				xsend(&c, 0, buf, chunk);
				done += chunk;
			} else {
				done += xrecv(&c, 1, buf, chunk);
			}
		}
	}
	double t = now() - t0;
	if (side == 1) _exit(0);
	wait(NULL);
	if (bw)
		printf("%-4s bw  %s: %6.2f GB/s  (%ld MiB in %.2f s, %zu-byte writes)\n", names[c.kind],
		       pinned ? "pinned  " : "unpinned", TOTAL / t / 1e9, TOTAL >> 20, t, chunk);
	else
		printf("%-4s lat %s: %7.2f us per round trip (%d round trips in %.2f s)\n", names[c.kind],
		       pinned ? "pinned  " : "unpinned", t / ROUNDS * 1e6, ROUNDS, t);
	if (c.kind == 2) { mq_unlink("/bench_ab"); mq_unlink("/bench_ba"); }
	return 0;
}
