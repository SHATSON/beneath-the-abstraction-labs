/* httpc.c - an HTTP/1.1 client and response parser from scratch.
 * Fetches each path in turn over ONE persistent connection, or over a new connection per path.
 * Usage: ./httpc [-n] HOST_IP PORT PATH...      (-n: a new connection for every request)
 * The parser is strict on purpose: it rejects anything it can't interpret unambiguously. */
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define MAX_HEADER 8192			/* status line + headers */
#define MAX_BODY (16 << 20)

struct conn { int fd; char buf[65536]; size_t len, pos; };	/* bytes received but not yet consumed */

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static int fill(struct conn *c)			/* read more bytes; 0 on EOF, -1 on error */
{
	if (c->pos > 0) { memmove(c->buf, c->buf + c->pos, c->len - c->pos); c->len -= c->pos; c->pos = 0; }
	if (c->len == sizeof c->buf) return -1;
	ssize_t n = recv(c->fd, c->buf + c->len, sizeof c->buf - c->len, 0);
	if (n > 0) c->len += n;
	return n > 0 ? 1 : n;
}

/* Return a pointer to the next line (CRLF stripped), or NULL on error/EOF. */
static char *getline_crlf(struct conn *c, size_t limit)
{
	for (;;) {
		char *start = c->buf + c->pos, *nl = memchr(start, '\n', c->len - c->pos);
		if (nl) {
			if (nl == start || nl[-1] != '\r') return NULL;	/* bare LF: reject */
			nl[-1] = 0;
			c->pos = nl + 1 - c->buf;
			return start;
		}
		if (c->len - c->pos > limit || fill(c) <= 0) return NULL;
	}
}

static int read_exact(struct conn *c, char *out, size_t n)
{
	while (c->len - c->pos < n) {
		size_t have = c->len - c->pos;
		memcpy(out, c->buf + c->pos, have);
		out += have; n -= have; c->pos = c->len;
		if (fill(c) <= 0) return -1;
	}
	memcpy(out, c->buf + c->pos, n);
	c->pos += n;
	return 0;
}

/* Parse one response. Returns the body length, or -1 if the response is malformed. */
static long response(struct conn *c, int *status, int *keepalive, char *body)
{
	char *line = getline_crlf(c, MAX_HEADER);
	int major, minor;
	if (!line || sscanf(line, "HTTP/%d.%d %3d", &major, &minor, status) != 3) return -1;
	printf("  status line: %s\n", line);
	*keepalive = minor >= 1;			/* HTTP/1.1 is persistent by default, 1.0 is not */
	long clen = -1;
	int chunked = 0, headers = 0;
	while ((line = getline_crlf(c, MAX_HEADER)) && *line) {
		if (++headers > 100 || *line == ' ' || *line == '\t') return -1;	/* no obsolete line folding */
		char *colon = strchr(line, ':');
		if (!colon || colon == line) return -1;
		for (char *p = line; p < colon; p++) if (!isgraph((unsigned char)*p)) return -1;	/* "Name :" is invalid */
		*colon = 0;
		char *v = colon + 1;
		while (*v == ' ' || *v == '\t') v++;
		if (!strcasecmp(line, "Content-Length")) {
			char *end;
			errno = 0;
			long n = strtol(v, &end, 10);
			if (*v < '0' || *v > '9' || *end || errno || n > MAX_BODY || (clen >= 0 && clen != n)) return -1;
			clen = n;
		} else if (!strcasecmp(line, "Transfer-Encoding")) {
			if (strcasecmp(v, "chunked")) return -1;	/* we support exactly one coding */
			chunked = 1;
		} else if (!strcasecmp(line, "Connection") && !strcasecmp(v, "close")) *keepalive = 0;
	}
	if (!line) return -1;
	if (chunked && clen >= 0) return -1;			/* both: the classic request-smuggling ambiguity */
	long total = 0;
	if (chunked) {
		for (;;) {
			line = getline_crlf(c, 64);
			char *end;
			if (!line || !isxdigit((unsigned char)*line)) return -1;
			long size = strtol(line, &end, 16);
			if ((*end && *end != ';') || size < 0 || total + size > MAX_BODY) return -1;
			printf("  chunk of %ld bytes\n", size);
			if (size == 0) break;
			if (read_exact(c, body + total, size) < 0) return -1;
			total += size;
			line = getline_crlf(c, 2);			/* the CRLF after the chunk data */
			if (!line || *line) return -1;
		}
		while ((line = getline_crlf(c, MAX_HEADER)) && *line) ;	/* trailer fields: skip */
		if (!line) return -1;
	} else if (clen >= 0) {
		if (read_exact(c, body, clen) < 0) return -1;
		total = clen;
	} else {						/* no length: the body ends when the server closes */
		*keepalive = 0;
		for (;;) {
			size_t have = c->len - c->pos;
			if (total + have > MAX_BODY) return -1;
			memcpy(body + total, c->buf + c->pos, have);
			total += have; c->pos = c->len;
			int r = fill(c);
			if (r == 0) break;
			if (r < 0) return -1;
		}
	}
	return total;
}

static int connect_to(const char *ip, int port)
{
	int s = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
	inet_pton(AF_INET, ip, &a.sin_addr);
	if (connect(s, (struct sockaddr *)&a, sizeof a) < 0) { perror("connect"); exit(1); }
	return s;
}

int main(int argc, char **argv)
{
	int fresh = argc > 1 && !strcmp(argv[1], "-n");
	if (argc < 4 + fresh) { fprintf(stderr, "usage: httpc [-n] HOST_IP PORT PATH...\n"); return 2; }
	const char *ip = argv[1 + fresh];
	int port = atoi(argv[2 + fresh]);
	static struct conn c;
	static char body[MAX_BODY];
	c.fd = -1;
	double start = now();
	for (int i = 3 + fresh; i < argc; i++) {
		if (c.fd < 0) { c.fd = connect_to(ip, port); c.len = c.pos = 0; }
		char req[1024];
		int n = snprintf(req, sizeof req, "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: httpc\r\n%s\r\n",
				 argv[i], ip, fresh ? "Connection: close\r\n" : "");
		send(c.fd, req, n, 0);
		printf("GET %s\n", argv[i]);
		int status, keepalive;
		long len = response(&c, &status, &keepalive, body);
		if (len < 0) { printf("  malformed response, closing the connection\n"); close(c.fd); c.fd = -1; continue; }
		printf("  %ld body bytes: \"%.*s\"%s\n", len, (int)(len > 30 ? 30 : len), body, len > 30 ? "..." : "");
		if (!keepalive || fresh) { close(c.fd); c.fd = -1; }
	}
	printf("total %.1f ms\n", (now() - start) * 1e3);
	return 0;
}
