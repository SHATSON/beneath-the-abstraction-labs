/* idlers.c - open N connections that never send anything, and hold them until killed.
 * Usage: ./idlers PORT N */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	if (argc < 3) { fprintf(stderr, "usage: idlers PORT N\n"); return 1; }
	int port = atoi(argv[1]), n = atoi(argv[2]), ok = 0;
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	for (int i = 0; i < n; i++) {
		int fd = socket(AF_INET, SOCK_STREAM, 0);
		if (connect(fd, (struct sockaddr *)&a, sizeof a) == 0) ok++; else { perror("connect"); break; }
	}
	printf("%d idle connections open\n", ok);
	fflush(stdout);
	pause();
}
