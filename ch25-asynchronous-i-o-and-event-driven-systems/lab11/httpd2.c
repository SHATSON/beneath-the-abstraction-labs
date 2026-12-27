/* httpd2.c - Lab 7's HTTP server plus backpressure, streamed static files, a connection limit
 * and graceful shutdown on SIGTERM/SIGINT. Usage: ./httpd2 PORT DOCROOT [MAXCONN] */
#include <ctype.h>
#include <signal.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include "../lab05/reactor.h"

#define MAXHDR 8192
#define MAXBODY (1 << 20)
#define HIGH (256 * 1024)		/* stop parsing requests above this much unsent output */
#define CHUNK (64 * 1024)		/* file data read per refill */
#define GRACE_MS 5000			/* how long shutdown waits for in-flight work */

static struct reactor R;
static const char *docroot;
static int lfd, nconn, maxconn, draining;
static long refused;

struct conn {
	int fd, closing;
	uint32_t interest;
	char *in; size_t inlen, inoff, incap;	/* parsed up to inoff */
	char *out; size_t outlen, outoff, outcap;
	struct timer *idle;
	int file_fd; off_t file_left;		/* a file body still to be streamed, or file_fd = -1 */
	struct conn *prev, *next;		/* list of open connections, for shutdown */
};
static struct conn *conns;

static size_t pending(struct conn *c) { return c->outlen - c->outoff; }
/* Backpressure: while a file is streaming or the client is behind, parse no new requests. */
#ifndef NO_BACKPRESSURE
static int busy(struct conn *c) { return c->file_fd >= 0 || pending(c) > HIGH; }
#else
static int busy(struct conn *c) { return c->file_fd >= 0; }	/* parse no matter how far behind the client is */
#endif

static void out_append(struct conn *c, const void *p, size_t n)
{
	if (c->outlen + n > c->outcap) {
		c->outcap = (c->outlen + n) * 2;
		c->out = realloc(c->out, c->outcap);
	}
	memcpy(c->out + c->outlen, p, n);
	c->outlen += n;
}

static void headers(struct conn *c, int status, const char *reason, const char *type, size_t len, int keep)
{
	char h[256];
	if (draining) keep = 0;			/* shutting down: tell the client this is the last one */
	int n = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Length: %zu\r\nContent-Type: %s\r\n%s\r\n",
			 status, reason, len, type, keep ? "" : "Connection: close\r\n");
	out_append(c, h, n);
	if (!keep) c->closing = 1;
}

static void respond(struct conn *c, int status, const char *reason, const char *type,
		    const void *body, size_t len, int keep)
{
	headers(c, status, reason, type, len, keep);
	out_append(c, body, len);
}

/* header() and handle_one(): as in Lab 7, with the read offset shown above */

static void serve_file(struct conn *c, const char *path, size_t plen, int keep)
{
	char fn[512];
	if (plen == 0 || plen > 200 || memmem(path, plen, "..", 2)) {
		respond(c, 404, "Not Found", "text/plain", "not found\n", 10, keep);
		return;
	}
	snprintf(fn, sizeof fn, "%s/%.*s", docroot, (int)plen, path);
	int fd = open(fn, O_RDONLY);
	struct stat sb;
	if (fd < 0 || fstat(fd, &sb) < 0 || !S_ISREG(sb.st_mode)) {
		if (fd >= 0) close(fd);
		respond(c, 404, "Not Found", "text/plain", "not found\n", 10, keep);
		return;
	}
	headers(c, 200, "OK", "application/octet-stream", sb.st_size, keep);
	c->file_fd = fd;			/* the body follows in CHUNK pieces as the client reads */
	c->file_left = sb.st_size;
}

static void conn_close(struct conn *c)
{
	reactor_cancel(&R, c->idle);
	reactor_unwatch(&R, c->fd);
	close(c->fd);
	if (c->file_fd >= 0) close(c->file_fd);
	if (c->prev) c->prev->next = c->next; else conns = c->next;
	if (c->next) c->next->prev = c->prev;
	free(c->in); free(c->out); free(c);
	nconn--;
	if (draining && nconn == 0) R.stop = 1;	/* the last connection finished: exit */
}

static void on_io(int fd, uint32_t events, void *arg);

static void update_interest(struct conn *c)
{
	/* Read only while we are willing to parse more; write only while something is queued. */
	uint32_t ev = (c->closing || busy(c) ? 0 : EPOLLIN) | (pending(c) || c->file_fd >= 0 ? EPOLLOUT : 0);
	if (ev != c->interest) {
		reactor_watch(&R, c->fd, ev, on_io, c);
		c->interest = ev;
	}
}

static int refill(struct conn *c)		/* move the next chunk of a streamed file into the buffer */
{
	if (c->file_fd < 0 || pending(c) >= CHUNK) return 0;
	if (c->outoff) { memmove(c->out, c->out + c->outoff, pending(c)); c->outlen -= c->outoff; c->outoff = 0; }
	size_t want = c->file_left < CHUNK ? c->file_left : CHUNK;
	if (c->outlen + want > c->outcap) { c->outcap = c->outlen + want; c->out = realloc(c->out, c->outcap); }
	ssize_t got = read(c->file_fd, c->out + c->outlen, want);	/* still a blocking file read */
	if (got <= 0) return -1;
	c->outlen += got;
	c->file_left -= got;
	if (c->file_left == 0) { close(c->file_fd); c->file_fd = -1; }
	return 0;
}

static int flush(struct conn *c)
{
	for (;;) {
		if (refill(c) < 0) return -1;
		if (!pending(c)) break;
		ssize_t w = write(c->fd, c->out + c->outoff, pending(c));
		if (w > 0) { c->outoff += w; continue; }
		if (w < 0 && errno == EAGAIN) return 0;
		if (w < 0 && errno == EINTR) continue;
		return -1;
	}
	c->outoff = c->outlen = 0;
	return 0;
}

static void parse(struct conn *c)		/* answer complete requests until busy */
{
	long used;
	while (!c->closing && !busy(c) && c->inoff < c->inlen && (used = handle_one(c)) != 0) {
		if (used < 0) break;
		c->inoff += used;			/* no memmove per request: Lab 7's quadratic cost */
	}
	if (c->inoff) {				/* one memmove for the whole batch */
		memmove(c->in, c->in + c->inoff, c->inlen - c->inoff);
		c->inlen -= c->inoff;
		c->inoff = 0;
	}
}

static void on_idle(void *arg) { conn_close(arg); }

static void on_io(int fd, uint32_t events, void *arg)
{
	struct conn *c = arg;
	if (events & (EPOLLIN | EPOLLHUP | EPOLLERR) && !busy(c) && !c->closing) {
		int eof = 0;
		for (;;) {
			if (c->incap - c->inlen < 4096) {
				if (c->incap >= MAXHDR + MAXBODY + 4096) break;	/* enough buffered */
				c->incap = c->incap ? c->incap * 2 : 8192;
				c->in = realloc(c->in, c->incap);
			}
			size_t room = c->incap - c->inlen;
			ssize_t n = read(fd, c->in + c->inlen, room);
			if (n > 0) { c->inlen += n; if ((size_t)n < room) break; continue; }
			if (n < 0 && errno == EAGAIN) break;
			if (n < 0 && errno == EINTR) continue;
			if (n < 0) { conn_close(c); return; }
			eof = 1;
			break;
		}
		parse(c);
		if (eof) c->closing = 1;
	}
	if (flush(c) < 0) { conn_close(c); return; }
	if (!busy(c)) parse(c);			/* output drained: answer requests we held back */
	if (flush(c) < 0 || (c->closing && !pending(c) && c->file_fd < 0)) { conn_close(c); return; }
	if (!c->closing && !busy(c) && !c->inlen && draining) { conn_close(c); return; }	/* idle while draining */
	reactor_cancel(&R, c->idle);
	c->idle = reactor_after(&R, 30000, on_idle, c);
	update_interest(c);
}

static void on_accept(int l, uint32_t events, void *arg)
{
	(void)events; (void)arg;
	int fd;
	while ((fd = accept(l, NULL, NULL)) >= 0) {
		if (nconn >= maxconn) {		/* over the limit: refuse cheaply rather than queue */
			static const char busy503[] = "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\nRetry-After: 1\r\n\r\n";
			if (write(fd, busy503, sizeof busy503 - 1) < 0) { /* best effort */ }
			close(fd);
			refused++;
			continue;
		}
		set_nonblock(fd); set_nodelay(fd);
		struct conn *c = calloc(1, sizeof *c);
		c->fd = fd;
		c->file_fd = -1;
		c->next = conns;
		if (conns) conns->prev = c;
		conns = c;
		nconn++;
		c->idle = reactor_after(&R, 30000, on_idle, c);
		reactor_watch(&R, fd, EPOLLIN, on_io, c);
		c->interest = EPOLLIN;
	}
}

static void on_deadline(void *arg) { (void)arg; fprintf(stderr, "grace period over: %d connections cut\n", nconn); R.stop = 1; }

static void on_signal(int sfd, uint32_t events, void *arg)
{
	(void)events; (void)arg;
	struct signalfd_siginfo si;
	if (read(sfd, &si, sizeof si) != sizeof si || draining) return;
	draining = 1;
	fprintf(stderr, "signal %u: draining %d connections (%ld refused so far)\n", si.ssi_signo, nconn, refused);
	reactor_unwatch(&R, lfd);		/* 1. stop accepting; new connections are refused by the kernel */
	close(lfd);
	for (struct conn *c = conns, *next; c; c = next) {	/* 2. close the idle ones now */
		next = c->next;
		if (!c->inlen && !pending(c) && c->file_fd < 0) conn_close(c);
	}
	if (nconn == 0) { R.stop = 1; return; }
	reactor_after(&R, GRACE_MS, on_deadline, NULL);	/* 3. busy ones get GRACE_MS to finish */
}

int main(int argc, char **argv)
{
	lfd = listen_on(argc > 1 ? atoi(argv[1]) : 8080, 4096);
	docroot = argc > 2 ? argv[2] : ".";
	maxconn = argc > 3 ? atoi(argv[3]) : 10000;
	set_nonblock(lfd);
	signal(SIGPIPE, SIG_IGN);		/* a client that vanishes mid-write must not kill us */
	sigset_t ss;
	sigemptyset(&ss); sigaddset(&ss, SIGTERM); sigaddset(&ss, SIGINT);
	sigprocmask(SIG_BLOCK, &ss, NULL);	/* deliver them through a descriptor instead */
	int sfd = signalfd(-1, &ss, SFD_NONBLOCK);
	reactor_init(&R, 65536);
	reactor_watch(&R, lfd, EPOLLIN, on_accept, NULL);
	reactor_watch(&R, sfd, EPOLLIN, on_signal, NULL);
	reactor_run(&R);
	fprintf(stderr, "exiting with %d connections open\n", nconn);
	return 0;
}
