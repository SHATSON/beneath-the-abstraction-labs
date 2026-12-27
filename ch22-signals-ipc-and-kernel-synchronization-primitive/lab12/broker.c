#define _GNU_SOURCE
/* broker.c - a publish/subscribe broker on a Unix SOCK_SEQPACKET socket, with epoll.
 * Messages: "S <topic>" subscribes; "P <topic> <payload>" publishes;
 * the broker forwards each publication, unchanged, to every subscriber of the topic.
 * Usage: ./broker [patience_ms]
 * With patience 0 (the default), a subscriber whose socket buffer is full loses the
 * message, and after MAXDROP losses it is disconnected as a slow consumer.
 * With patience > 0, the broker waits up to that long for the subscriber to make
 * room (back-pressure: meanwhile it reads nothing, so publishers block), and
 * disconnects it if it does not. */
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define PATH	"/tmp/lab12.sock"
#define MAXC	1024
#define MAXDROP	100

struct client {
	int fd;
	pid_t pid;			/* from SO_PEERCRED */
	char topic[32];			/* "" = not a subscriber */
	long drops;
};
static struct client *cl[MAXC];		/* indexed by fd */
static long npub, nfwd, ndrop;
static volatile sig_atomic_t stop;
static int patience;			/* ms */
static void on_term(int s) { (void)s; stop = 1; }

static void drop_client(int ep, struct client *c, const char *why)
{
	fprintf(stderr, "broker: pid %d (fd %d) %s\n", c->pid, c->fd, why);
	epoll_ctl(ep, EPOLL_CTL_DEL, c->fd, NULL);
	close(c->fd);
	cl[c->fd] = NULL;
	free(c);
}

int main(int argc, char **argv)
{
	patience = argc > 1 ? atoi(argv[1]) : 0;
	signal(SIGPIPE, SIG_IGN);		/* a dead peer must give EPIPE, not kill us */
	struct sigaction sa = { .sa_handler = on_term };
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);

	int ls = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	struct sockaddr_un a = { .sun_family = AF_UNIX, .sun_path = PATH };
	unlink(PATH);
	if (bind(ls, (struct sockaddr *)&a, sizeof a) || listen(ls, 128)) { perror("bind/listen"); return 1; }
	int ep = epoll_create1(EPOLL_CLOEXEC);
	struct epoll_event ev = { .events = EPOLLIN, .data.fd = ls };
	epoll_ctl(ep, EPOLL_CTL_ADD, ls, &ev);
	fprintf(stderr, "broker: listening on %s, patience %d ms\n", PATH, patience);

	struct epoll_event evs[64];
	char msg[4096];
	while (!stop) {
		int n = epoll_wait(ep, evs, 64, -1);
		if (n < 0) { if (errno == EINTR) continue; perror("epoll_wait"); break; }
		for (int i = 0; i < n; i++) {
			int fd = evs[i].data.fd;
			if (fd == ls) {			/* new connections */
				int c;
				while ((c = accept4(ls, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC)) >= 0) {
					if (c >= MAXC) { close(c); continue; }
					struct client *k = calloc(1, sizeof *k);
					struct ucred cr;
					socklen_t len = sizeof cr;
					getsockopt(c, SOL_SOCKET, SO_PEERCRED, &cr, &len);
					k->fd = c;
					k->pid = cr.pid;
					cl[c] = k;
					struct epoll_event e = { .events = EPOLLIN | EPOLLRDHUP, .data.fd = c };
					epoll_ctl(ep, EPOLL_CTL_ADD, c, &e);
				}
				continue;
			}
			struct client *k = cl[fd];
			if (!k) continue;
			for (;;) {			/* read every message waiting on this client */
				ssize_t r = recv(fd, msg, sizeof msg - 1, 0);
				if (r == 0 || (r < 0 && errno != EAGAIN)) { drop_client(ep, k, "disconnected"); break; }
				if (r < 0) break;	/* EAGAIN: drained */
				msg[r] = 0;
				if (msg[0] == 'S') {
					snprintf(k->topic, sizeof k->topic, "%.31s", msg + 2);
				} else if (msg[0] == 'P') {
					npub++;
					size_t tl = strcspn(msg + 2, " ");
					for (int s = 0; s < MAXC; s++) {
						struct client *t = cl[s];
						if (!t || !t->topic[0] || strncmp(t->topic, msg + 2, tl) || t->topic[tl]) continue;
						if (send(s, msg, r, MSG_DONTWAIT) == r) { nfwd++; continue; }
						if (errno == EAGAIN && patience) {
							struct pollfd pf = { .fd = s, .events = POLLOUT };
							if (poll(&pf, 1, patience) == 1 && send(s, msg, r, MSG_DONTWAIT) == r) {
								nfwd++;
								continue;
							}
							drop_client(ep, t, "no room within the patience limit: disconnected");
						} else if (errno == EAGAIN) {
							ndrop++;
							if (++t->drops >= MAXDROP) drop_client(ep, t, "too slow: disconnected");
						} else {
							drop_client(ep, t, "send failed");
						}
						if (!cl[fd]) break;	/* the publisher was itself dropped */
					}
					if (!cl[fd]) break;
				}
			}
		}
	}
	fprintf(stderr, "broker: %ld publications, %ld deliveries, %ld dropped\n", npub, nfwd, ndrop);
	unlink(PATH);
	return 0;
}
