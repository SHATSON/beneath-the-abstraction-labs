#define _GNU_SOURCE
/* pubsub.c - clients for broker.c
 *   ./pubsub sub TOPIC N     subscribe, receive N messages, check the sequence
 *   ./pubsub pub TOPIC N     publish N messages "P TOPIC <seq>"
 *   ./pubsub stall TOPIC     subscribe and never read */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
	if (argc < 3) { fprintf(stderr, "usage: pubsub sub|pub|stall TOPIC [N]\n"); return 2; }
	long n = argc > 3 ? atol(argv[3]) : 0;
	int s = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
	struct sockaddr_un a = { .sun_family = AF_UNIX, .sun_path = "/tmp/lab12.sock" };
	if (connect(s, (struct sockaddr *)&a, sizeof a)) { perror("connect"); return 1; }
	char m[256];
	int len;

	if (!strcmp(argv[1], "pub")) {
		double t0 = now();
		for (long i = 1; i <= n; i++) {
			len = snprintf(m, sizeof m, "P %s %ld", argv[2], i);
			if (send(s, m, len, 0) != len) { perror("send"); return 1; }
		}
		printf("pub %d: sent %ld in %.3f s\n", getpid(), n, now() - t0);
		return 0;
	}
	len = snprintf(m, sizeof m, "S %s", argv[2]);
	if (send(s, m, len, 0) != len) return 1;
	if (!strcmp(argv[1], "stall"))
		pause();			/* subscribed, never reads */

	long got = 0, last = 0, gaps = 0, lost = 0;
	double t0 = 0;
	while (got < n) {
		ssize_t r = recv(s, m, sizeof m - 1, 0);
		if (r <= 0) { printf("sub %d: connection closed after %ld messages\n", getpid(), got); break; }
		m[r] = 0;
		if (!got) t0 = now();
		long seq = atol(strrchr(m, ' ') + 1);
		if (seq != last + 1) { gaps++; lost += seq - last - 1; }
		last = seq;
		got++;
		if (seq == n) break;		/* the final message: stop even if some were lost */
	}
	printf("sub %d: received %ld, last seq %ld, %ld gaps (%ld lost), %.3f s\n",
	       getpid(), got, last, gaps, lost, now() - t0);
	return 0;
}
