/* blocking.c - one client at a time: accept, echo until the client closes, repeat.
 * Usage: ./blocking PORT */
#include "../common/net.h"

int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 9001, 128);
	char in[4096], out[OUTBUF(4096)];
	for (;;) {
		int fd = accept(lfd, NULL, NULL);	/* blocks until a client connects */
		if (fd < 0) continue;
		set_nodelay(fd);
		struct proto p = { 0 };
		ssize_t n;
		while ((n = read(fd, in, sizeof in)) > 0)	/* blocks until this client sends */
			if (write_all(fd, out, proto_feed(&p, in, n, out)) < 0) break;
		close(fd);
	}
}
