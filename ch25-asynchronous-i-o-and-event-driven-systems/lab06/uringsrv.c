/* uringsrv.c - echo (or -DHTTP) server on io_uring: one multishot accept, one multishot recv
 * per connection reading into a ring of kernel-selected buffers, and sends.
 * Usage: ./uringsrv PORT */
#include <liburing.h>
#include "../common/net.h"

#define NBUF 4096			/* provided buffers, power of two */
#define BUFSZ 2048
#define BGID 0

enum { ACCEPT, RECV, SEND };
struct op { int kind, fd; char *buf; unsigned len, off; int bid; struct proto *p; };	/* one per in-flight request */

static struct io_uring ring;
static struct io_uring_buf_ring *br;
static char *bufs;
static struct proto st[65536];
static long cqes, submits;

static struct io_uring_sqe *sqe(void)
{
	struct io_uring_sqe *s = io_uring_get_sqe(&ring);
	if (!s) { io_uring_submit(&ring); submits++; s = io_uring_get_sqe(&ring); }	/* SQ full: flush */
	return s;
}

static void give_back(int bid)		/* return a buffer to the kernel's pool */
{
	io_uring_buf_ring_add(br, bufs + bid * BUFSZ, BUFSZ, bid, io_uring_buf_ring_mask(NBUF), 0);
	io_uring_buf_ring_advance(br, 1);
}

static void arm_recv(int fd)
{
	struct op *o = calloc(1, sizeof *o);
	*o = (struct op){ .kind = RECV, .fd = fd };
	struct io_uring_sqe *s = sqe();
	io_uring_prep_recv_multishot(s, fd, NULL, 0, 0);	/* the kernel picks the buffer */
	s->flags |= IOSQE_BUFFER_SELECT;
	s->buf_group = BGID;
	io_uring_sqe_set_data(s, o);
}

static void arm_send(struct op *o)
{
	struct io_uring_sqe *s = sqe();
	io_uring_prep_send(s, o->fd, o->buf + o->off, o->len - o->off, 0);
	io_uring_sqe_set_data(s, o);
}

int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 9300, 4096);
	struct io_uring_params pr = { .flags = IORING_SETUP_SINGLE_ISSUER | IORING_SETUP_DEFER_TASKRUN };
	if (io_uring_queue_init_params(4096, &ring, &pr) < 0) die("io_uring_queue_init");
	int err;
	br = io_uring_setup_buf_ring(&ring, NBUF, BGID, 0, &err);
	if (!br) { errno = -err; die("io_uring_setup_buf_ring"); }
	bufs = malloc((size_t)NBUF * BUFSZ);
	for (int i = 0; i < NBUF; i++) give_back(i);

	struct op acc = { .kind = ACCEPT, .fd = lfd };
	struct io_uring_sqe *s = sqe();
	io_uring_prep_multishot_accept(s, lfd, NULL, NULL, 0);	/* one request, many connections */
	io_uring_sqe_set_data(s, &acc);

	for (;;) {
		io_uring_submit_and_wait(&ring, 1);	/* submit everything queued, wait for >= 1 completion */
		submits++;
		struct io_uring_cqe *c;
		unsigned head, n = 0;
		io_uring_for_each_cqe(&ring, head, c) {
			n++;
			struct op *o = io_uring_cqe_get_data(c);
			int res = c->res, more = c->flags & IORING_CQE_F_MORE;
			if (o->kind == ACCEPT) {
				if (res >= 0) { set_nodelay(res); st[res] = (struct proto){ 0 }; arm_recv(res); }
				if (!more) {			/* the multishot request ended: re-arm it */
					s = sqe();
					io_uring_prep_multishot_accept(s, lfd, NULL, NULL, 0);
					io_uring_sqe_set_data(s, &acc);
				}
			} else if (o->kind == RECV) {
				if (res > 0) {
					int bid = c->flags >> IORING_CQE_BUFFER_SHIFT;
					struct op *snd = calloc(1, sizeof *snd);
					*snd = (struct op){ .kind = SEND, .fd = o->fd, .bid = -1 };
#ifdef HTTP
					snd->buf = malloc(OUTBUF(BUFSZ));
					snd->len = proto_feed(&st[o->fd], bufs + bid * BUFSZ, res, snd->buf);
					give_back(bid);		/* response copied out: recycle at once */
#else
					snd->buf = bufs + bid * BUFSZ;	/* echo straight from the received buffer */
					snd->len = res;
					snd->bid = bid;			/* recycled when the send completes */
#endif
					if (snd->len) arm_send(snd); else { free(snd->buf); free(snd); }
				}
				if (res == 0 || (res < 0 && res != -ENOBUFS)) {	/* EOF or error */
					close(o->fd);
					free(o);
				} else if (!more) {		/* out of buffers, or the kernel ended it */
					int fd = o->fd;
					free(o);
					arm_recv(fd);
				}
			} else {				/* SEND */
				if (res > 0 && o->off + res < o->len) {	/* short send: send the rest */
					o->off += res;
					arm_send(o);
					continue;
				}
				if (o->bid >= 0) give_back(o->bid); else free(o->buf);
				free(o);
			}
		}
		io_uring_cq_advance(&ring, n);
		cqes += n;
	}
}
