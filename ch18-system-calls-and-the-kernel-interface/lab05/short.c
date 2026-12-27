/* short.c: system calls may do less than you asked */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char buf[1 << 20];

int main(void)
{
	int p[2]; if (pipe(p)) return 1;
	printf("pipe capacity: %d bytes\n", fcntl(p[1], F_GETPIPE_SZ));

	fcntl(p[1], F_SETFL, O_NONBLOCK);                    /* non-blocking writer */
	ssize_t w = write(p[1], buf, 100000);
	printf("write(100000) to an empty non-blocking pipe: %zd\n", w);
	w = write(p[1], buf, 100000);
	printf("write(100000) again: %zd (%s)\n", w, w < 0 ? strerror(errno) : "");

	ssize_t r = read(p[0], buf, sizeof buf);
	printf("read(1 MiB) from the pipe: %zd\n", r);

	if (fork() == 0) {                                   /* a writer that sends 10 x 1000 bytes, slowly */
		for (int i = 0; i < 10; i++) { (void)!write(p[1], buf, 1000); usleep(20000); }
		_exit(0);
	}
	close(p[1]);
	long total = 0; int calls = 0;
	while ((r = read(p[0], buf, sizeof buf)) > 0) { total += r; calls++; }
	printf("reading 10000 bytes sent in 10 pieces took %d read() calls\n", calls);

	int f = open("/proc/self/status", O_RDONLY);         /* even files: read until 0 */
	calls = 0; total = 0;
	while ((r = read(f, buf, 100)) > 0) { total += r; calls++; }
	printf("/proc/self/status: %ld bytes in %d reads of up to 100\n", total, calls);
	return 0;
}
