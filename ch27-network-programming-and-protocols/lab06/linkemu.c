/* linkemu.c - a user-space link emulator: forwards Ethernet frames between two interfaces,
 * adding a one-way delay, random loss and a bandwidth limit with a finite queue, like a slow WAN
 * link. A stand-in for "tc qdisc ... netem" on kernels built without it.
 * Usage: linkemu IF1 IF2 DELAY_MS LOSS_PERCENT RATE_MBIT QUEUE_PACKETS */
#include <arpa/inet.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define SLOTS 4096
#define FRAME 2048

struct frame { double release; int len; unsigned char data[FRAME]; };
struct dir {
	int in, out;			/* receive on in, transmit on out */
	struct frame *q;		/* ring of queued frames */
	int head, count;
	double link_free;		/* when the emulated wire finishes serializing the last frame */
	long rx, lost, overflow, tx;
};

static double delay, loss, rate, now_cache;
static int qlimit;

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static int open_if(const char *name)
{
	int s = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
	if (s < 0) { perror("socket"); exit(1); }
	struct sockaddr_ll a = { .sll_family = AF_PACKET, .sll_protocol = htons(ETH_P_ALL), .sll_ifindex = if_nametoindex(name) };
	if (!a.sll_ifindex || bind(s, (struct sockaddr *)&a, sizeof a) < 0) { perror(name); exit(1); }
	struct packet_mreq m = { .mr_ifindex = a.sll_ifindex, .mr_type = PACKET_MR_PROMISC };
	setsockopt(s, SOL_PACKET, PACKET_ADD_MEMBERSHIP, &m, sizeof m);	/* frames for any MAC address */
	return s;
}

static void receive(struct dir *d)
{
	struct frame tmp;
	struct sockaddr_ll from; socklen_t fl = sizeof from;
	int n = recvfrom(d->in, tmp.data, FRAME, MSG_DONTWAIT, (struct sockaddr *)&from, &fl);
	if (n <= 0 || from.sll_pkttype == PACKET_OUTGOING) return;	/* ignore our own transmissions */
	d->rx++;
	if (drand48() * 100 < loss) { d->lost++; return; }
	double t = now_cache;
	int waiting = 0;		/* frames still waiting for the wire; those already sent are "in flight" */
	for (int i = d->count - 1; i >= 0 && d->q[(d->head + i) % SLOTS].release - delay > t; i--) waiting++;
	if (waiting >= qlimit) { d->overflow++; return; }		/* tail drop: the queue is full */
	double start = d->link_free > t ? d->link_free : t;		/* wait for the wire to be free */
	d->link_free = start + (n + 24) * 8 / (rate * 1e6);		/* + preamble, FCS and inter-frame gap */
	struct frame *f = &d->q[(d->head + d->count) % SLOTS];
	memcpy(f->data, tmp.data, n);
	f->len = n;
	f->release = d->link_free + delay;
	d->count++;
}

static void transmit(struct dir *d)
{
	while (d->count && d->q[d->head].release <= now_cache) {
		struct frame *f = &d->q[d->head];
		if (send(d->out, f->data, f->len, 0) == f->len) d->tx++;
		d->head = (d->head + 1) % SLOTS;
		d->count--;
	}
}

int main(int argc, char **argv)
{
	if (argc != 7) { fprintf(stderr, "usage: linkemu IF1 IF2 DELAY_MS LOSS_PERCENT RATE_MBIT QUEUE_PACKETS\n"); return 2; }
	delay = atof(argv[3]) / 1000; loss = atof(argv[4]); rate = atof(argv[5]); qlimit = atoi(argv[6]);
	if (qlimit > SLOTS) qlimit = SLOTS;
	srand48(time(NULL));
	int s1 = open_if(argv[1]), s2 = open_if(argv[2]);
	struct dir d[2] = { { .in = s1, .out = s2 }, { .in = s2, .out = s1 } };
	for (int i = 0; i < 2; i++) d[i].q = malloc(sizeof(struct frame) * SLOTS);
	double last_report = now();
	for (;;) {
		now_cache = now();
		double next = now_cache + 0.1;
		for (int i = 0; i < 2; i++)
			if (d[i].count && d[i].q[d[i].head].release < next) next = d[i].q[d[i].head].release;
		int ms = (int)((next - now_cache) * 1000);
		struct pollfd p[2] = { { s1, POLLIN, 0 }, { s2, POLLIN, 0 } };
		poll(p, 2, ms > 0 ? ms : 0);
		now_cache = now();
		for (int i = 0; i < 2; i++)
			if (p[i].revents & POLLIN)
				for (int k = 0; k < 64; k++) { long before = d[i].rx; receive(&d[i]); if (d[i].rx == before) break; }
		for (int i = 0; i < 2; i++) transmit(&d[i]);
		if (now_cache - last_report > 10) {
			last_report = now_cache;
			for (int i = 0; i < 2; i++)
				fprintf(stderr, "dir %d: rx %ld lost %ld overflow %ld tx %ld queued %d\n",
					i, d[i].rx, d[i].lost, d[i].overflow, d[i].tx, d[i].count);
		}
	}
}
