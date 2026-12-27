/* epollsrv.c - single-threaded echo server on epoll, level- or edge-triggered.
 * Build with -DET for edge-triggered mode, -DBUF=n to shrink the read buffer, and
 * -DBUG_NO_DRAIN to read only once per event (correct for LT, a bug for ET).
 * Usage: ./epollsrv PORT */
#include <sys/epoll.h>
#include "../common/net.h"

#ifndef BUF
#define BUF 4096
#endif
#ifdef ET
#define MODE EPOLLET
#else
#define MODE 0
#endif

static struct proto st[65536];
static char in[BUF], out[OUTBUF(BUF)];

/* Returns 0 to keep the connection, -1 to close it. */
static int serve(int fd)
{
	for (;;) {
		ssize_t n = read(fd, in, sizeof in);
		if (n > 0) {
			if (write_all(fd, out, proto_feed(&st[fd], in, n, out)) < 0) return -1;
#ifdef BUG_NO_DRAIN
			return 0;			/* one read per event */
#endif
#ifndef ET
			return 0;			/* level-triggered: epoll will tell us again if more is waiting */
#endif
			continue;			/* edge-triggered: we must read until EAGAIN */
		}
		if (n < 0 && errno == EAGAIN) return 0;
		if (n < 0 && errno == EINTR) continue;
		return -1;				/* EOF or error */
	}
}

int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 9005, 4096);
	set_nonblock(lfd);
	int ep = epoll_create1(0);
	struct epoll_event e = { .events = EPOLLIN | MODE, .data.fd = lfd };
	epoll_ctl(ep, EPOLL_CTL_ADD, lfd, &e);
	struct epoll_event ev[512];
	for (;;) {
		int k = epoll_wait(ep, ev, 512, -1);	/* returns only ready fds: no scan of idle ones */
		for (int i = 0; i < k; i++) {
			int fd = ev[i].data.fd;
			if (fd == lfd) {
				int c;
				while ((c = accept(lfd, NULL, NULL)) >= 0) {	/* ET: accept until EAGAIN too */
					set_nonblock(c); set_nodelay(c);
					st[c] = (struct proto){ 0 };
					struct epoll_event ce = { .events = EPOLLIN | MODE, .data.fd = c };
					epoll_ctl(ep, EPOLL_CTL_ADD, c, &ce);
				}
				continue;
			}
			if (serve(fd) < 0) close(fd);		/* close() also removes fd from the epoll set */
		}
	}
}
