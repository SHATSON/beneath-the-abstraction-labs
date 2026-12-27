/* test.c - exercise /dev/scratch0 through its ioctls */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "scratch.h"

int main(void)
{
	int fd = open("/dev/scratch0", O_RDWR), n;
	char buf[16];

	if (fd < 0) { perror("open"); return 1; }
	ioctl(fd, SCRATCH_GET_SIZE, &n);
	printf("size after earlier writes: %d\n", n);
	ioctl(fd, SCRATCH_CLEAR);
	ioctl(fd, SCRATCH_GET_SIZE, &n);
	printf("size after SCRATCH_CLEAR: %d\n", n);
	n = 'z';
	ioctl(fd, SCRATCH_FILL, &n);
	lseek(fd, 4090, SEEK_SET);
	n = read(fd, buf, sizeof buf);
	printf("read at 4090 returned %d bytes: %.*s\n", n, n, buf);
	n = write(fd, "abcdefghij", 10);
	printf("write of 10 bytes at offset 4096 returned %d (%s)\n", n, n < 0 ? strerror(errno) : "");
	/* call first, then read errno: arguments of one call are evaluated in unspecified order */
	int r = ioctl(fd, 0x1234);
	printf("ioctl 0x1234 returned %d (%s)\n", r, strerror(errno));
	r = ioctl(fd, SCRATCH_GET_SIZE, (int *)8);
	printf("SCRATCH_GET_SIZE with a bad pointer returned %d (%s)\n", r, strerror(errno));
	printf("ioctl numbers: CLEAR %#lx, GET_SIZE %#lx, FILL %#lx\n", (unsigned long)SCRATCH_CLEAR,
	       (unsigned long)SCRATCH_GET_SIZE, (unsigned long)SCRATCH_FILL);
	return 0;
}
