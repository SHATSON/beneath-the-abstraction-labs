/* net.h - helpers shared by every server in this chapter.
 * The protocol is either echo (default) or, with -DHTTP, a minimal HTTP/1.1 responder that
 * answers every request (each "\r\n\r\n") with a fixed 200 response, so wrk and oha can drive it. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static inline void die(const char *what) { perror(what); exit(1); }

static inline int listen_on(int port, int backlog)
{
	int fd = socket(AF_INET, SOCK_STREAM, 0), one = 1;
	if (fd < 0) die("socket");
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port),
				 .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	if (bind(fd, (struct sockaddr *)&a, sizeof a) < 0) die("bind");
	if (listen(fd, backlog) < 0) die("listen");
	return fd;
}

static inline void set_nonblock(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK); }
static inline void set_nodelay(int fd) { int one = 1; setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); }

/* Per-connection protocol state: how much of "\r\n\r\n" we have matched so far. */
struct proto { int matched; };

static const char RESP[] = "HTTP/1.1 200 OK\r\nContent-Length: 13\r\nContent-Type: text/plain\r\n\r\nHello, world!";

/* Turn n input bytes into the bytes to send back; returns how many were written to out.
 * out must hold at least n bytes (echo) or (n / 4 + 1) * sizeof RESP bytes (HTTP). */
static inline size_t proto_feed(struct proto *p, const char *in, size_t n, char *out)
{
#ifndef HTTP
	(void)p;
	memcpy(out, in, n);
	return n;
#else
	static const char end[] = "\r\n\r\n";
	size_t o = 0;
	for (size_t i = 0; i < n; i++) {
		p->matched = in[i] == end[p->matched] ? p->matched + 1 : (in[i] == '\r');
		if (p->matched == 4) {
			memcpy(out + o, RESP, sizeof RESP - 1);
			o += sizeof RESP - 1;
			p->matched = 0;
		}
	}
	return o;
#endif
}
#ifdef HTTP
#define OUTBUF(n) ((n) / 4 * sizeof RESP + sizeof RESP)	/* worst case: a request every 4 bytes */
#else
#define OUTBUF(n) (n)
#endif

/* Write everything, even on a non-blocking socket: on EAGAIN, wait for this one fd.
 * A shortcut that stalls the whole event loop on one slow client; Lab 11 removes it. */
static inline int write_all(int fd, const char *b, size_t n)
{
	while (n) {
		ssize_t w = write(fd, b, n);
		if (w > 0) { b += w; n -= w; continue; }
		if (w < 0 && errno == EAGAIN) {
			struct pollfd p = { .fd = fd, .events = POLLOUT };
			poll(&p, 1, -1);
			continue;
		}
		if (w < 0 && errno == EINTR) continue;
		return -1;
	}
	return 0;
}
