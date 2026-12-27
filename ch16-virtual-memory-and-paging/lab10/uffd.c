/* uffd.c: demand paging in user space. A region starts empty; every first touch
 * of a page stops the toucher, and our handler thread fetches the page's contents
 * from a "backing store" (a file read with pread) and installs it with UFFDIO_COPY.
 *
 * usage: uffd BACKING_FILE
 */
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/userfaultfd.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define PAGE 4096UL
#define SIZE (64UL << 20)

static int uffd, backing;
static char *region;
static long served;                         /* faults the handler resolved */
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static void *handler(void *arg)
{
	char *page = aligned_alloc(PAGE, PAGE);
	for (;;) {
		struct pollfd pfd = { .fd = uffd, .events = POLLIN };
		if (poll(&pfd, 1, -1) < 0) { perror("poll"); exit(1); }
		struct uffd_msg msg;
		if (read(uffd, &msg, sizeof msg) != sizeof msg) continue;
		if (msg.event != UFFD_EVENT_PAGEFAULT) { fprintf(stderr, "unexpected event %d\n", msg.event); continue; }
		uintptr_t addr = msg.arg.pagefault.address & ~(PAGE - 1);
		off_t off = addr - (uintptr_t)region;
		if (pread(backing, page, PAGE, off) != (ssize_t)PAGE) { perror("pread"); exit(1); }  /* "fetch" it */
		/* Count first: UFFDIO_COPY wakes the faulting thread, which may read 'served' at once. */
		__atomic_add_fetch(&served, 1, __ATOMIC_SEQ_CST);
		struct uffdio_copy copy = { .dst = addr, .src = (uintptr_t)page, .len = PAGE, .mode = 0 };
		if (ioctl(uffd, UFFDIO_COPY, &copy) < 0) { perror("UFFDIO_COPY"); exit(1); }        /* install + wake */
	}
	return arg;
}

int main(int argc, char **argv)
{
	backing = open(argv[1], O_RDONLY);
	uffd = syscall(SYS_userfaultfd, O_CLOEXEC | O_NONBLOCK);
	if (uffd < 0) { perror("userfaultfd"); return 1; }
	struct uffdio_api api = { .api = UFFD_API };
	if (ioctl(uffd, UFFDIO_API, &api)) { perror("UFFDIO_API"); return 1; }

	region = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	struct uffdio_register reg = { .range = { (uintptr_t)region, SIZE }, .mode = UFFDIO_REGISTER_MODE_MISSING };
	if (ioctl(uffd, UFFDIO_REGISTER, &reg)) { perror("UFFDIO_REGISTER"); return 1; }
	pthread_t t; pthread_create(&t, NULL, handler, NULL);

	/* Touch 1000 random pages, then check a sample of pages against the file. */
	char *check = malloc(PAGE); srand(7);
	double t0 = now();
	for (int i = 0; i < 1000; i++) {
		size_t pg = rand() % (SIZE / PAGE);
		volatile char c = region[pg * PAGE + 100]; (void)c;      /* first touch: blocks until served */
	}
	double t1 = now();
	long first = __atomic_load_n(&served, __ATOMIC_SEQ_CST);
	printf("1000 random first touches: %ld faults served, %.1f us per touch\n", first, (t1 - t0) / 1000 * 1e6);
	int bad = 0;
	for (size_t pg = 0; pg < SIZE / PAGE; pg += 97) {            /* sample pages, touched or not */
		if (pread(backing, check, PAGE, pg * PAGE) != (ssize_t)PAGE) return 1;
		bad += memcmp(region + pg * PAGE, check, PAGE) != 0;
	}
	printf("checked %lu sampled pages against the file: %d mismatches, %ld faults served in total\n",
	       SIZE / PAGE / 97 + 1, bad, __atomic_load_n(&served, __ATOMIC_SEQ_CST));
	long before = __atomic_load_n(&served, __ATOMIC_SEQ_CST);
	t0 = now();
	for (size_t off = 0; off < SIZE; off += PAGE) { volatile char c = region[off]; (void)c; }
	double t3 = now() - t0;
	long after = __atomic_load_n(&served, __ATOMIC_SEQ_CST);
	printf("touching all %lu pages: %ld more faults (%ld in total), %.1f us per fault\n",
	       SIZE / PAGE, after - before, after, t3 / (after - before) * 1e6);
	return 0;
}
