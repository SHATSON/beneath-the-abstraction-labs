/* selectsrv.c - single-threaded echo server using select(). Usage: ./selectsrv PORT */
#include <sys/select.h>
#include "../common/net.h"

int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 9003, 4096), maxfd = lfd;
	set_nonblock(lfd);
	static struct proto st[65536];
	fd_set all;					/* every fd we watch; select overwrites its argument */
	FD_ZERO(&all);
	FD_SET(lfd, &all);
	char in[4096], out[OUTBUF(4096)];
	for (;;) {
		fd_set rd = all;
		if (select(maxfd + 1, &rd, NULL, NULL, NULL) < 0) die("select");
		for (int fd = 0; fd <= maxfd; fd++) {	/* O(maxfd) scan, every time */
			if (!FD_ISSET(fd, &rd)) continue;
			if (fd == lfd) {
				int c;
				while ((c = accept(lfd, NULL, NULL)) >= 0) {
					set_nonblock(c); set_nodelay(c);
					st[c] = (struct proto){ 0 };
					FD_SET(c, &all);	/* undefined behaviour if c >= FD_SETSIZE */
					if (c > maxfd) maxfd = c;
				}
				continue;
			}
			ssize_t n = read(fd, in, sizeof in);
			if (n > 0) { if (write_all(fd, out, proto_feed(&st[fd], in, n, out)) == 0) continue; }
			else if (n < 0 && errno == EAGAIN) continue;
			FD_CLR(fd, &all);
			close(fd);
		}
	}
}
