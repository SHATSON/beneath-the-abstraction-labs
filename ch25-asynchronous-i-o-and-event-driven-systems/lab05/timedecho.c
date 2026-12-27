/* timedecho.c - echo server on the reactor, with an idle timeout per connection and a
 * once-a-second statistics timer. -DLAZY keeps one timer per connection and re-arms it only
 * when it fires; -DSLOW_MS=n makes every read callback block for n ms.
 * Usage: ./timedecho PORT IDLE_MS */
#include "reactor.h"

static struct reactor R;
static int idle_ms, nconn;
static long served, timeouts;
struct conn { int fd; struct timer *timer; struct proto p; uint64_t last_active; };

static void on_idle(void *arg)			/* the connection said nothing for idle_ms */
{
	struct conn *c = arg;
#ifdef LAZY
	uint64_t quiet_ms = (mono_ns() - c->last_active) / 1000000;
	if (quiet_ms < (uint64_t)idle_ms) {	/* it was active since: sleep for the remainder */
		c->timer = reactor_after(&R, idle_ms - quiet_ms, on_idle, c);
		return;
	}
#endif
	reactor_unwatch(&R, c->fd);
	close(c->fd);
	free(c);
	timeouts++; nconn--;
}

static void on_read(int fd, uint32_t events, void *arg)
{
	(void)events;
	struct conn *c = arg;
	static char in[4096], out[OUTBUF(4096)];
	ssize_t n = read(fd, in, sizeof in);
	if (n < 0 && errno == EAGAIN) return;
	if (n <= 0 || write_all(fd, out, proto_feed(&c->p, in, n, out)) < 0) {
		reactor_cancel(&R, c->timer);	/* otherwise on_idle would free c a second time */
		reactor_unwatch(&R, fd);
		close(fd);
		free(c);
		nconn--;
		return;
	}
	served++;
#ifdef SLOW_MS
	struct timespec ts = { 0, SLOW_MS * 1000000L };
	nanosleep(&ts, NULL);			/* a callback that blocks the whole loop */
#endif
#ifdef LAZY
	c->last_active = mono_ns();		/* one store; the timer checks it when it fires */
#else
	reactor_cancel(&R, c->timer);		/* activity: restart the idle clock */
	c->timer = reactor_after(&R, idle_ms, on_idle, c);
#endif
}

static void on_accept(int lfd, uint32_t events, void *arg)
{
	(void)events; (void)arg;
	int fd;
	while ((fd = accept(lfd, NULL, NULL)) >= 0) {
		set_nonblock(fd); set_nodelay(fd);
		struct conn *c = calloc(1, sizeof *c);
		c->fd = fd;
		c->last_active = mono_ns();
		c->timer = reactor_after(&R, idle_ms, on_idle, c);
		reactor_watch(&R, fd, EPOLLIN, on_read, c);
		nconn++;
	}
}

static void on_tick(void *arg)
{
	(void)arg;
	printf("tick: %d open, %ld requests, %ld idle timeouts, %d timers queued, worst lateness %.1f ms\n",
	       nconn, served, timeouts, R.nheap, R.late_max_ns / 1e6);
	fflush(stdout);
	served = 0;
	R.late_max_ns = 0;
	reactor_after(&R, 1000, on_tick, NULL);	/* re-arm: a periodic timer is a one-shot that renews */
}

int main(int argc, char **argv)
{
	int lfd = listen_on(argc > 1 ? atoi(argv[1]) : 9200, 4096);
	idle_ms = argc > 2 ? atoi(argv[2]) : 2000;
	set_nonblock(lfd);
	reactor_init(&R, 65536);
	reactor_watch(&R, lfd, EPOLLIN, on_accept, NULL);
	reactor_after(&R, 1000, on_tick, NULL);
	reactor_run(&R);
}
