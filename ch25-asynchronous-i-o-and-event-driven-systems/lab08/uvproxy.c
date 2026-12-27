/* uvproxy.c - TCP proxy on libuv: each client connection gets its own upstream connection, and
 * bytes are copied in both directions. Reading from one side pauses while the other side's write
 * queue holds more than HIGH bytes (backpressure). Usage: ./uvproxy LISTEN_PORT UPSTREAM_PORT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uv.h>

#define HIGH (256 * 1024)

static struct sockaddr_in upstream;

struct side;
struct pair { uv_tcp_t client, server; int closed, up; uv_connect_t conn; };
struct wreq { uv_write_t req; uv_buf_t buf; uv_stream_t *from; };

static uv_stream_t *peer(struct pair *p, uv_stream_t *s)
{
	return s == (uv_stream_t *)&p->client ? (uv_stream_t *)&p->server : (uv_stream_t *)&p->client;
}

static void on_closed(uv_handle_t *h)
{
	struct pair *p = h->data;
	if (++p->closed == 2) free(p);		/* both handles gone: free the pair */
}

static void close_pair(struct pair *p)
{
	if (!uv_is_closing((uv_handle_t *)&p->client)) uv_close((uv_handle_t *)&p->client, on_closed);
	if (!uv_is_closing((uv_handle_t *)&p->server)) uv_close((uv_handle_t *)&p->server, on_closed);
}

static void alloc_cb(uv_handle_t *h, size_t suggested, uv_buf_t *buf)
{
	(void)h;
	buf->base = malloc(suggested);
	buf->len = suggested;
}

static void on_read(uv_stream_t *s, ssize_t n, const uv_buf_t *buf);

static void on_written(uv_write_t *req, int status)
{
	struct wreq *w = (struct wreq *)req;
	uv_stream_t *to = req->handle;
	free(w->buf.base);
	/* the destination drained below the limit: resume reading from the source */
	if (status == 0 && !uv_is_closing((uv_handle_t *)w->from) && !uv_is_active((uv_handle_t *)w->from)
	    && uv_stream_get_write_queue_size(to) < HIGH)
		uv_read_start(w->from, alloc_cb, on_read);
	free(w);
}

static void on_read(uv_stream_t *s, ssize_t n, const uv_buf_t *buf)
{
	struct pair *p = s->data;
	if (n < 0) {				/* EOF or error on either side: tear both down */
		free(buf->base);
		close_pair(p);
		return;
	}
	if (n == 0) { free(buf->base); return; }	/* EAGAIN: nothing to do */
	uv_stream_t *to = peer(p, s);
	struct wreq *w = malloc(sizeof *w);
	w->buf = uv_buf_init(buf->base, n);
	w->from = s;
	uv_write(&w->req, to, &w->buf, 1, on_written);
#ifndef NO_BACKPRESSURE
	if (uv_stream_get_write_queue_size(to) >= HIGH)
		uv_read_stop(s);			/* backpressure: don't read faster than we can write */
#endif
}

static void on_upstream(uv_connect_t *req, int status)
{
	struct pair *p = req->data;
	if (status < 0) { fprintf(stderr, "upstream: %s\n", uv_strerror(status)); close_pair(p); return; }
	uv_tcp_nodelay(&p->server, 1);
	uv_read_start((uv_stream_t *)&p->client, alloc_cb, on_read);
	uv_read_start((uv_stream_t *)&p->server, alloc_cb, on_read);
}

static void on_accept(uv_stream_t *ls, int status)
{
	if (status < 0) return;
	struct pair *p = calloc(1, sizeof *p);
	uv_tcp_init(ls->loop, &p->client);
	uv_tcp_init(ls->loop, &p->server);
	p->client.data = p->server.data = p->conn.data = p;
	if (uv_accept(ls, (uv_stream_t *)&p->client) < 0) { close_pair(p); return; }
	uv_tcp_nodelay(&p->client, 1);
	uv_tcp_connect(&p->conn, &p->server, (struct sockaddr *)&upstream, on_upstream);
}

int main(int argc, char **argv)
{
	if (argc < 3) { fprintf(stderr, "usage: uvproxy LISTEN_PORT UPSTREAM_PORT\n"); return 1; }
	uv_loop_t *loop = uv_default_loop();
	uv_ip4_addr("127.0.0.1", atoi(argv[2]), &upstream);
	struct sockaddr_in a;
	uv_ip4_addr("127.0.0.1", atoi(argv[1]), &a);
	uv_tcp_t ls;
	uv_tcp_init(loop, &ls);
	uv_tcp_bind(&ls, (struct sockaddr *)&a, 0);
	int r = uv_listen((uv_stream_t *)&ls, 4096, on_accept);
	if (r < 0) { fprintf(stderr, "listen: %s\n", uv_strerror(r)); return 1; }
	return uv_run(loop, UV_RUN_DEFAULT);
}
