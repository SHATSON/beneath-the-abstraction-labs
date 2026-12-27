/* openloop.c: time 100,000 open()+close() pairs */
#include <fcntl.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
int main(void)
{
	struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
	for (int i = 0; i < 100000; i++) close(open("/etc/hostname", O_RDONLY));
	clock_gettime(CLOCK_MONOTONIC, &b);
	printf("%.0f ns per open+close\n", ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / 100000);
	return 0;
}
