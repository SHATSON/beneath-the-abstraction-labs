/* pollsrv.c - single-threaded echo server using poll(). Usage: ./pollsrv PORT */
#include "../common/net.h"

#define MAXC 65536
int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 9004, 4096);
	set_nonblock(lfd);
	static struct pollfd pf[MAXC];
	static struct proto st[MAXC];
	int n = 1;
	pf[0] = (struct pollfd){ .fd = lfd, .events = POLLIN };
	char in[4096], out[OUTBUF(4096)];
	for (;;) {
		if (poll(pf, n, -1) < 0) die("poll");	/* the kernel walks all n entries */
		for (int i = n - 1; i >= 0; i--) {	/* backwards, so removal by swap is safe */
			if (!pf[i].revents) continue;
			if (pf[i].fd == lfd) {
				int c;
				while ((c = accept(lfd, NULL, NULL)) >= 0 && n < MAXC) {
					set_nonblock(c); set_nodelay(c);
					st[n] = (struct proto){ 0 };
					pf[n++] = (struct pollfd){ .fd = c, .events = POLLIN };
				}
				continue;
			}
			ssize_t r = read(pf[i].fd, in, sizeof in);
			if (r > 0) { if (write_all(pf[i].fd, out, proto_feed(&st[i], in, r, out)) == 0) continue; }
			else if (r < 0 && errno == EAGAIN) continue;
			close(pf[i].fd);
			pf[i] = pf[--n];			/* move the last entry into the hole */
			st[i] = st[n];
		}
	}
}
