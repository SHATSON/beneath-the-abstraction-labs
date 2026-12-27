/* reactor.h - a small single-threaded reactor: epoll for I/O readiness, a binary heap of timers.
 * Callbacks run on the loop thread and must not block. */
#include <stdint.h>
#include <sys/epoll.h>
#include <time.h>
#include "../common/net.h"

typedef void (*io_cb)(int fd, uint32_t events, void *arg);
typedef void (*timer_cb)(void *arg);

struct timer { uint64_t when, id; timer_cb cb; void *arg; int cancelled; };

struct reactor {
	int ep, stop;
	struct { io_cb cb; void *arg; } *io;		/* indexed by fd */
	int nio;
	struct timer **heap;				/* min-heap of pointers, ordered by when, then id */
	int nheap, capheap;
	uint64_t next_id;
	uint64_t late_max_ns, fired;			/* how late timers ran: worst case, count */
};

static inline uint64_t mono_ns(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000000u + t.tv_nsec;
}

static inline void reactor_init(struct reactor *r, int maxfd)
{
	*r = (struct reactor){ .ep = epoll_create1(0), .nio = maxfd };
	r->io = calloc(maxfd, sizeof *r->io);
}

/* Watch fd for events (EPOLLIN, EPOLLOUT); called again, it changes the events. */
static inline void reactor_watch(struct reactor *r, int fd, uint32_t events, io_cb cb, void *arg)
{
	int op = r->io[fd].cb ? EPOLL_CTL_MOD : EPOLL_CTL_ADD;
	r->io[fd].cb = cb;
	r->io[fd].arg = arg;
	struct epoll_event e = { .events = events, .data.fd = fd };
	if (epoll_ctl(r->ep, op, fd, &e) < 0) die("epoll_ctl");
}

static inline void reactor_unwatch(struct reactor *r, int fd)
{
	epoll_ctl(r->ep, EPOLL_CTL_DEL, fd, NULL);
	r->io[fd].cb = NULL;
}

static inline int t_less(struct timer *a, struct timer *b)
{
	return a->when < b->when || (a->when == b->when && a->id < b->id);
}

/* Run cb after delay_ms milliseconds; the returned handle can be passed to reactor_cancel
 * until the timer has fired. */
static inline struct timer *reactor_after(struct reactor *r, uint64_t delay_ms, timer_cb cb, void *arg)
{
	if (r->nheap == r->capheap) {
		r->capheap = r->capheap ? 2 * r->capheap : 64;
		r->heap = realloc(r->heap, r->capheap * sizeof *r->heap);
	}
	struct timer *t = malloc(sizeof *t);
	*t = (struct timer){ mono_ns() + delay_ms * 1000000u, ++r->next_id, cb, arg, 0 };
	int i = r->nheap++;
	while (i > 0 && t_less(t, r->heap[(i - 1) / 2])) {	/* sift up */
		r->heap[i] = r->heap[(i - 1) / 2];
		i = (i - 1) / 2;
	}
	r->heap[i] = t;
	return t;
}

/* O(1): mark it; the entry is freed, not run, when it reaches the top of the heap. */
static inline void reactor_cancel(struct reactor *r, struct timer *t) { (void)r; t->cancelled = 1; }

static inline struct timer *heap_pop(struct reactor *r)
{
	struct timer *top = r->heap[0], *last = r->heap[--r->nheap];
	int i = 0;
	for (;;) {					/* sift down */
		int c = 2 * i + 1;
		if (c >= r->nheap) break;
		if (c + 1 < r->nheap && t_less(r->heap[c + 1], r->heap[c])) c++;
		if (!t_less(r->heap[c], last)) break;
		r->heap[i] = r->heap[c];
		i = c;
	}
	if (r->nheap) r->heap[i] = last;
	return top;
}

static inline void reactor_run(struct reactor *r)
{
	struct epoll_event ev[256];
	while (!r->stop) {
		int timeout = -1;			/* sleep until the next timer is due */
		if (r->nheap) {
			uint64_t now = mono_ns(), when = r->heap[0]->when;
			timeout = when <= now ? 0 : (int)((when - now + 999999) / 1000000);	/* round up */
		}
		int k = epoll_wait(r->ep, ev, 256, timeout);
		for (int i = 0; i < k; i++) {
			int fd = ev[i].data.fd;
			if (r->io[fd].cb) r->io[fd].cb(fd, ev[i].events, r->io[fd].arg);
		}
		uint64_t now = mono_ns();
		while (r->nheap && r->heap[0]->when <= now) {	/* run every timer that is due */
			struct timer *t = heap_pop(r);
			if (!t->cancelled) {
				if (now - t->when > r->late_max_ns) r->late_max_ns = now - t->when;
				r->fired++;
				t->cb(t->arg);
			}
			free(t);
		}
	}
}
