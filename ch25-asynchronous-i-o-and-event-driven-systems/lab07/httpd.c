/* httpd.c - an HTTP/1.1 server on the Lab 5 reactor. Parses requests incrementally (requests may
 * arrive in pieces or several at once), supports keep-alive and pipelining, Content-Length bodies,
 * GET / , GET /static/<file>, POST /echo. Output is buffered per connection and flushed when the
 * socket is writable. Usage: ./httpd PORT DOCROOT */
#include <ctype.h>
#include <sys/stat.h>
#include "../lab05/reactor.h"

#define MAXHDR 8192			/* request line + headers */
#define MAXBODY (1 << 20)

static struct reactor R;
static const char *docroot;

struct conn {
	int fd, closing;
	uint32_t interest;			/* what epoll currently watches for */
	char *in; size_t inlen, incap;		/* bytes received, not yet parsed */
	char *out; size_t outlen, outoff, outcap;	/* bytes to send */
	struct timer *idle;
};

static void out_append(struct conn *c, const void *p, size_t n)
{
	if (c->outlen + n > c->outcap) {
		c->outcap = (c->outlen + n) * 2;
		c->out = realloc(c->out, c->outcap);
	}
	memcpy(c->out + c->outlen, p, n);
	c->outlen += n;
}

static void respond(struct conn *c, int status, const char *reason, const char *type,
		    const void *body, size_t len, int keep)
{
	char h[256];
	int n = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Length: %zu\r\nContent-Type: %s\r\n%s\r\n",
			 status, reason, len, type, keep ? "" : "Connection: close\r\n");
	out_append(c, h, n);
	out_append(c, body, len);
	if (!keep) c->closing = 1;
}

/* Case-insensitive search for a header's value in [h, end). Returns NULL if absent. */
static const char *header(const char *h, const char *end, const char *name, size_t *vlen)
{
	size_t nl = strlen(name);
	for (const char *line = h; line < end; ) {
		const char *eol = memmem(line, end - line, "\r\n", 2);
		if (!eol) break;
		if ((size_t)(eol - line) > nl && line[nl] == ':' && !strncasecmp(line, name, nl)) {
			const char *v = line + nl + 1;
			while (v < eol && (*v == ' ' || *v == '\t')) v++;
			*vlen = eol - v;
			return v;
		}
		line = eol + 2;
	}
	return NULL;
}

static void serve_file(struct conn *c, const char *path, size_t plen, int keep)
{
	char fn[512];
	if (plen == 0 || plen > 200 || memmem(path, plen, "..", 2)) {	/* no escaping the docroot */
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
	char *body = malloc(sb.st_size);
	ssize_t got = read(fd, body, sb.st_size);	/* blocking file read: see the text */
	close(fd);
	respond(c, 200, "OK", "application/octet-stream", body, got > 0 ? got : 0, keep);
	free(body);
}

/* Try to parse and answer one request from c->in. Returns bytes consumed, 0 if the request is
 * still incomplete, -1 if the connection must be closed after the error response. */
static long handle_one(struct conn *c)
{
	char *end = memmem(c->in, c->inlen, "\r\n\r\n", 4);
	if (!end) {
		if (c->inlen > MAXHDR) {
			respond(c, 431, "Request Header Fields Too Large", "text/plain", "headers too large\n", 18, 0);
			return -1;
		}
		return 0;				/* wait for more bytes */
	}
	char *line_end = memmem(c->in, end + 2 - c->in, "\r\n", 2);
	char *sp1 = memchr(c->in, ' ', line_end - c->in);
	char *sp2 = sp1 ? memchr(sp1 + 1, ' ', line_end - sp1 - 1) : NULL;
	if (!sp1 || !sp2 || line_end - sp2 - 1 != 8 || memcmp(sp2 + 1, "HTTP/1.", 7)) {
		respond(c, 400, "Bad Request", "text/plain", "bad request line\n", 17, 0);
		return -1;
	}
	const char *method = c->in, *path = sp1 + 1;
	size_t mlen = sp1 - c->in, plen = sp2 - path;
	int http10 = sp2[8] == '0';
	const char *hdrs = line_end + 2, *hend = end + 2;
	size_t vlen;
	const char *v = header(hdrs, hend, "Connection", &vlen);
	int keep = http10 ? (v && vlen == 10 && !strncasecmp(v, "keep-alive", 10))
			  : !(v && vlen == 5 && !strncasecmp(v, "close", 5));
	size_t body = 0;
	if ((v = header(hdrs, hend, "Content-Length", &vlen))) {
		char num[24] = { 0 };
		if (vlen == 0 || vlen > 20) goto bad_length;
		memcpy(num, v, vlen);
		for (size_t i = 0; i < vlen; i++) if (!isdigit((unsigned char)num[i])) goto bad_length;
		body = strtoull(num, NULL, 10);
		if (body > MAXBODY) {
			respond(c, 413, "Content Too Large", "text/plain", "body too large\n", 15, 0);
			return -1;
		}
	}
	if (header(hdrs, hend, "Transfer-Encoding", &vlen)) {	/* chunked bodies: not supported */
		respond(c, 501, "Not Implemented", "text/plain", "no chunked bodies\n", 18, 0);
		return -1;
	}
	size_t total = (end + 4 - c->in) + body;
	if (c->inlen < total) return 0;		/* body not complete yet */
	const char *b = end + 4;
	if (mlen == 3 && !memcmp(method, "GET", 3) && plen == 1 && *path == '/')
		respond(c, 200, "OK", "text/plain", "Hello, world!", 13, keep);
	else if (mlen == 3 && !memcmp(method, "GET", 3) && plen > 8 && !memcmp(path, "/static/", 8))
		serve_file(c, path + 8, plen - 8, keep);
	else if (mlen == 4 && !memcmp(method, "POST", 4) && plen == 5 && !memcmp(path, "/echo", 5))
		respond(c, 200, "OK", "application/octet-stream", b, body, keep);
	else
		respond(c, 404, "Not Found", "text/plain", "not found\n", 10, keep);
	return total;
bad_length:
	respond(c, 400, "Bad Request", "text/plain", "bad content-length\n", 19, 0);
	return -1;
}

static void conn_close(struct conn *c)
{
	reactor_cancel(&R, c->idle);
	reactor_unwatch(&R, c->fd);
	close(c->fd);
	free(c->in); free(c->out); free(c);
}

static void on_io(int fd, uint32_t events, void *arg);

static void update_interest(struct conn *c)	/* watch for writability only while output is pending */
{
	uint32_t ev = (c->closing ? 0 : EPOLLIN) | (c->outoff < c->outlen ? EPOLLOUT : 0);
	if (ev != c->interest) {		/* a system call only when something changed */
		reactor_watch(&R, c->fd, ev, on_io, c);
		c->interest = ev;
	}
}

static int flush(struct conn *c)		/* returns -1 on a fatal error */
{
	while (c->outoff < c->outlen) {
		ssize_t w = write(c->fd, c->out + c->outoff, c->outlen - c->outoff);
		if (w > 0) { c->outoff += w; continue; }
		if (w < 0 && errno == EAGAIN) return 0;	/* socket buffer full: wait for EPOLLOUT */
		if (w < 0 && errno == EINTR) continue;
		return -1;
	}
	c->outoff = c->outlen = 0;
	return 0;
}

static void on_idle(void *arg) { conn_close(arg); }

static void on_io(int fd, uint32_t events, void *arg)
{
	struct conn *c = arg;
	if (events & (EPOLLIN | EPOLLHUP | EPOLLERR)) {
		int eof = 0;
		for (;;) {
			if (c->incap - c->inlen < 4096) {
				c->incap = c->incap ? c->incap * 2 : 8192;
				c->in = realloc(c->in, c->incap);
			}
			size_t room = c->incap - c->inlen;
			ssize_t n = read(fd, c->in + c->inlen, room);
			if (n > 0) {
				c->inlen += n;
				if ((size_t)n < room) break;	/* short read: the socket is drained (LT will tell us if not) */
				continue;
			}
			if (n < 0 && errno == EAGAIN) break;
			if (n < 0 && errno == EINTR) continue;
			if (n < 0) { conn_close(c); return; }	/* error: nothing to answer */
			eof = 1;			/* EOF: the client may still want answers */
			break;
		}
		long used;				/* answer every complete request: pipelining */
		while (!c->closing && c->inlen && (used = handle_one(c)) != 0) {
			if (used < 0) break;
			memmove(c->in, c->in + used, c->inlen - used);
			c->inlen -= used;
		}
		if (eof) c->closing = 1;		/* answer what we have, then close */
		reactor_cancel(&R, c->idle);
		c->idle = reactor_after(&R, 30000, on_idle, c);
	}
	if (flush(c) < 0 || (c->closing && c->outlen == 0)) { conn_close(c); return; }
	update_interest(c);
}

static void on_accept(int lfd, uint32_t events, void *arg)
{
	(void)events; (void)arg;
	int fd;
	while ((fd = accept(lfd, NULL, NULL)) >= 0) {
		set_nonblock(fd); set_nodelay(fd);
		struct conn *c = calloc(1, sizeof *c);
		c->fd = fd;
		c->idle = reactor_after(&R, 30000, on_idle, c);
		reactor_watch(&R, fd, EPOLLIN, on_io, c);
		c->interest = EPOLLIN;
	}
}

int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 8080, 4096);
	docroot = argc > 2 ? argv[2] : ".";
	set_nonblock(lfd);
	reactor_init(&R, 65536);
	reactor_watch(&R, lfd, EPOLLIN, on_accept, NULL);
	reactor_run(&R);
}
