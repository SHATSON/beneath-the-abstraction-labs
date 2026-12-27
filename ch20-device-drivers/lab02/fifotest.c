/* fifotest.c - drive /dev/fifo: non-blocking behaviour, poll(), and a slow consumer */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main(void)
{
	char buf[256];

	/* line-buffer stdout so the child's lines appear as they happen: _exit() skips stdio
	   flushing, and setvbuf() must come before any other use of the stream */
	setvbuf(stdout, NULL, _IOLBF, 0);
	int fd = open("/dev/fifo", O_RDWR | O_NONBLOCK);
	ssize_t n = read(fd, buf, sizeof buf);
	printf("non-blocking read of the empty fifo: %zd (%s)\n", n, n < 0 ? strerror(errno) : "");
	memset(buf, 'x', 100);
	n = write(fd, buf, 100);
	printf("non-blocking write of 100 bytes: %zd\n", n);
	n = write(fd, buf, 100);
	printf("another write: %zd (%s)\n", n, n < 0 ? strerror(errno) : "");
	struct pollfd p = { fd, POLLIN | POLLOUT, 0 };
	poll(&p, 1, 0);
	printf("poll on a full fifo: %s%s\n", p.revents & POLLIN ? "POLLIN " : "", p.revents & POLLOUT ? "POLLOUT" : "");
	n = read(fd, buf, sizeof buf);
	printf("read: %zd bytes\n", n);
	close(fd);

	/* a writer that blocks: the child writes 1000 bytes; the parent reads 100 every 50 ms */
	double t0 = now();
	if (fork() == 0) {
		int w = open("/dev/fifo", O_WRONLY);
		memset(buf, 'y', 250);
		int total = 0;
		while (total < 1000) {
			n = write(w, buf, 1000 - total < 250 ? 1000 - total : 250);
			printf("  writer: wrote %zd at +%.0f ms\n", n, (now() - t0) * 1000);
			total += n;
		}
		_exit(0);
	}
	int r = open("/dev/fifo", O_RDONLY), total = 0;
	while (total < 1000) {
		struct pollfd q = { r, POLLIN, 0 };
		int ready = poll(&q, 1, 2000);		/* wait for data, at most 2 s */
		n = read(r, buf, 100);
		printf("reader: poll=%d, read %zd at +%.0f ms\n", ready, n, (now() - t0) * 1000);
		total += n;
		usleep(50000);
	}
	wait(NULL);
	return 0;
}
