/* coecho_c.c - the same coroutine echo server in C, with the state machine written by hand
 * using switch-based "protothread" macros. Usage: ./coecho_c PORT */
#include <sys/epoll.h>
#include "../common/net.h"

/* Resume at the last CO_AWAIT: each one records its line number as the state. Locals do NOT
 * survive a CO_AWAIT; everything that must live across it is a field of the coroutine struct. */
#define CO_BEGIN(co)	switch ((co)->state) { case 0:
#define CO_AWAIT(co, ready_expr) do { (co)->state = __LINE__; __attribute__((fallthrough)); case __LINE__: if (!(ready_expr)) return 0; } while (0)
#define CO_END(co)	} (co)->state = -1; return 1

static int ep;

struct echo_co { int state, fd; ssize_t n; char buf[4096]; };	/* the "frame", made explicit */

static int wait_readable(int fd, void *co)
{
	struct epoll_event e = { .events = EPOLLIN | EPOLLONESHOT, .data.ptr = co };
	if (epoll_ctl(ep, EPOLL_CTL_MOD, fd, &e) < 0) epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e);
	return 0;
}

/* Returns 1 when finished. Called once to start, then again on every wake-up. */
static int echo_step(struct echo_co *co, int woken)
{
	CO_BEGIN(co);
	for (;;) {
		wait_readable(co->fd, co);
		CO_AWAIT(co, woken);			/* first pass: not woken, so suspend */
		woken = 0;
		while ((co->n = read(co->fd, co->buf, sizeof co->buf)) > 0) write_all(co->fd, co->buf, co->n);
		if (co->n == 0 || (co->n < 0 && errno != EAGAIN)) break;
	}
	close(co->fd);
	CO_END(co);
}

int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 9401, 4096);
	set_nonblock(lfd);
	ep = epoll_create1(0);
	struct epoll_event e = { .events = EPOLLIN, .data.ptr = NULL };	/* NULL marks the listener */
	epoll_ctl(ep, EPOLL_CTL_ADD, lfd, &e);
	printf("sizeof(struct echo_co) = %zu bytes\n", sizeof(struct echo_co));
	fflush(stdout);
	struct epoll_event ev[256];
	for (;;) {
		int k = epoll_wait(ep, ev, 256, -1);
		for (int i = 0; i < k; i++) {
			struct echo_co *co = ev[i].data.ptr;
			if (!co) {
				int fd;
				while ((fd = accept(lfd, NULL, NULL)) >= 0) {
					set_nonblock(fd); set_nodelay(fd);
					struct echo_co *c = calloc(1, sizeof *c);
					c->fd = fd;
					if (echo_step(c, 0)) free(c);	/* run to its first CO_AWAIT */
				}
				continue;
			}
			if (echo_step(co, 1)) free(co);		/* resume where it left off */
		}
	}
}
