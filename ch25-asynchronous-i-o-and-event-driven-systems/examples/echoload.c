/* echoload.c - closed-loop load generator for the echo servers.
 * Opens C connections, each sends a 64-byte message and waits for the echo before sending
 * the next. Reports throughput and latency percentiles. Usage: ./echoload PORT CONNS SECONDS */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define MSG 64
static long now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000L + t.tv_nsec; }
static int cmp(const void *a, const void *b) { long x = *(long *)a, y = *(long *)b; return (x > y) - (x < y); }

struct c { int fd, got; long sent_at, done; };

int main(int argc, char **argv)
{
	if (argc < 4) { fprintf(stderr, "usage: echoload PORT CONNS SECONDS\n"); return 1; }
	int port = atoi(argv[1]), n = atoi(argv[2]), secs = atoi(argv[3]);
	struct c *cs = calloc(n, sizeof *cs);
	long cap = 50000000, nlat = 0, *lat = malloc(cap * sizeof *lat), errors = 0, opened = 0;
	int ep = epoll_create1(0);
	char msg[MSG], buf[4096];
	memset(msg, 'x', MSG);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	for (int i = 0; i < n; i++) {
		cs[i].fd = socket(AF_INET, SOCK_STREAM, 0);
		if (connect(cs[i].fd, (struct sockaddr *)&a, sizeof a) < 0) {
			if (!errors) perror("connect");		/* report the first failure only */
			close(cs[i].fd); cs[i].fd = -1; errors++; continue;
		}
		int one = 1; setsockopt(cs[i].fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
		opened++;
	}
	long t0 = now_ns(), end = t0 + secs * 1000000000L;
	for (int i = 0; i < n; i++) {
		if (cs[i].fd < 0) continue;
		struct epoll_event e = { .events = EPOLLIN, .data.u32 = i };
		epoll_ctl(ep, EPOLL_CTL_ADD, cs[i].fd, &e);
		cs[i].sent_at = now_ns();
		if (write(cs[i].fd, msg, MSG) != MSG) errors++;
	}
	struct epoll_event ev[256];
	while (now_ns() < end) {
		int k = epoll_wait(ep, ev, 256, 100);
		for (int j = 0; j < k; j++) {
			struct c *c = &cs[ev[j].data.u32];
			ssize_t r = read(c->fd, buf, sizeof buf);
			if (r <= 0) { errors++; epoll_ctl(ep, EPOLL_CTL_DEL, c->fd, NULL); close(c->fd); c->fd = -1; continue; }
			c->got += r;
			if (c->got >= MSG) {			/* full echo back: record and send the next */
				long t = now_ns();
				if (nlat < cap) lat[nlat++] = t - c->sent_at;
				c->got -= MSG;
				c->done++;
				c->sent_at = t;
				if (write(c->fd, msg, MSG) != MSG) errors++;
			}
		}
	}
	double el = (now_ns() - t0) / 1e9;
	long starved = 0;				/* connected, but never got a single reply */
	for (int i = 0; i < n; i++) if (cs[i].fd >= 0 && cs[i].done == 0) starved++;
	qsort(lat, nlat, sizeof *lat, cmp);
#define P(q) (nlat ? lat[(long)((q) * (nlat - 1))] / 1000.0 : 0)
	printf("%ld/%d conns (%ld starved), %.0f req/s, latency us: p50 %.0f p90 %.0f p99 %.0f p99.9 %.0f max %.0f, errors %ld\n",
	       opened, n, starved, nlat / el, P(.5), P(.9), P(.99), P(.999), nlat ? lat[nlat - 1] / 1000.0 : 0, errors);
	return 0;
}
