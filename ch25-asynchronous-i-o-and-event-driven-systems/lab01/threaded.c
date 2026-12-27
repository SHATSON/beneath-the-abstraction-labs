/* threaded.c - one thread per connection, each running the blocking loop.
 * Usage: ./threaded PORT */
#include <pthread.h>
#include "../common/net.h"

static void *serve(void *arg)
{
	int fd = (int)(long)arg;
	char in[4096], *out = malloc(OUTBUF(4096));	/* 84 KB in HTTP mode: too big for a 64 KB stack */
	struct proto p = { 0 };
	ssize_t n;
	while ((n = read(fd, in, sizeof in)) > 0)
		if (write_all(fd, out, proto_feed(&p, in, n, out)) < 0) break;
	free(out);
	close(fd);
	return NULL;
}

int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 9002, 4096);
	pthread_attr_t at;
	pthread_attr_init(&at);
	pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
	pthread_attr_setstacksize(&at, 64 * 1024);	/* the default 8 MB is mostly untouched, but reserved */
	for (;;) {
		int fd = accept(lfd, NULL, NULL);
		if (fd < 0) { perror("accept"); continue; }
		set_nodelay(fd);
		pthread_t t;
		if (pthread_create(&t, &at, serve, (void *)(long)fd) != 0) { perror("pthread_create"); close(fd); }
	}
}
