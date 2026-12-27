/* rudp.c - a reliable transfer over UDP: sliding window with cumulative ACKs (Go-Back-N).
 * A window of 1 is stop-and-wait.
 *   ./rudp recv PORT                       receive one transfer, print its size and hash
 *   ./rudp send HOST PORT BYTES WINDOW     send BYTES of pseudo-random data
 * Data packet: seq (4 bytes) | flags (1) | payload (up to 1400). ACK: next expected seq (4 bytes).
 * The retransmission timeout follows RFC 6298: SRTT and RTTVAR from samples of packets that
 * were not retransmitted (Karn's rule), RTO = SRTT + 4 RTTVAR, doubled after each timeout. */
#include <arpa/inet.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define PAYLOAD 1400
#define MAXWIN 1024
#define FLAG_FIN 1
#ifndef MIN_RTO
#define MIN_RTO 0.2		/* seconds; Linux TCP uses 200 ms, RFC 6298 recommends 1 s */
#endif

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static uint8_t data_byte(uint64_t i) { return (uint8_t)((i * 2654435761u) >> 13); }	/* reproducible content */

static uint64_t fnv(uint64_t h, const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
	return h;
}

static void put32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static int receiver(int port)
{
	int s = socket(AF_INET, SOCK_DGRAM, 0);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
	if (bind(s, (struct sockaddr *)&a, sizeof a) < 0) { perror("bind"); return 1; }
	uint32_t expected = 0;
	uint64_t hash = 1469598103934665603ull, bytes = 0;
	long dup = 0;
	uint8_t pkt[5 + PAYLOAD], ack[4];
	for (;;) {
		struct sockaddr_in peer; socklen_t pl = sizeof peer;
		int n = recvfrom(s, pkt, sizeof pkt, 0, (struct sockaddr *)&peer, &pl);
		if (n < 5) continue;
		uint32_t seq = get32(pkt);
		if (seq == expected) {			/* in order: deliver */
			hash = fnv(hash, pkt + 5, n - 5);
			bytes += n - 5;
			expected++;
		} else dup++;				/* Go-Back-N receivers discard out-of-order packets */
		put32(ack, expected);			/* cumulative ACK: everything before this has arrived */
		sendto(s, ack, 4, 0, (struct sockaddr *)&peer, pl);
		if (seq == expected - 1 && (pkt[4] & FLAG_FIN)) {
			for (int i = 0; i < 3; i++) sendto(s, ack, 4, 0, (struct sockaddr *)&peer, pl);	/* final ACK, a few times */
			printf("received %llu bytes in %u packets, hash %016llx, %ld out-of-order or duplicate\n",
			       (unsigned long long)bytes, expected, (unsigned long long)hash, dup);
			return 0;
		}
	}
}

static int sender(const char *host, int port, long total, int win)
{
	int s = socket(AF_INET, SOCK_DGRAM, 0);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
	inet_pton(AF_INET, host, &a.sin_addr);
	connect(s, (struct sockaddr *)&a, sizeof a);
	uint32_t npkts = (total + PAYLOAD - 1) / PAYLOAD, base = 0, next = 0;
	static double sent_at[MAXWIN];		/* indexed by seq % MAXWIN */
	static char retransmitted[MAXWIN];
	double srtt = 0, rttvar = 0, rto = 1.0, timer = 0;
	long sends = 0, timeouts = 0;
	uint64_t hash = 1469598103934665603ull;
	double start = now();
	while (base < npkts) {
		while (next < npkts && next < base + (uint32_t)win) {	/* fill the window */
			uint8_t pkt[5 + PAYLOAD];
			long off = (long)next * PAYLOAD, len = total - off < PAYLOAD ? total - off : PAYLOAD;
			put32(pkt, next);
			pkt[4] = next == npkts - 1 ? FLAG_FIN : 0;
			for (long i = 0; i < len; i++) pkt[5 + i] = data_byte(off + i);
			if (next >= base && sent_at[next % MAXWIN] == 0) hash = fnv(hash, pkt + 5, len);
			send(s, pkt, 5 + len, 0);
			sends++;
			sent_at[next % MAXWIN] = now();
			if (next == base) timer = now() + rto;
			next++;
		}
		struct pollfd p = { s, POLLIN, 0 };
		int ms = (int)((timer - now()) * 1000);
		if (poll(&p, 1, ms > 0 ? ms : 0) > 0) {
			uint8_t ack[4];
			if (recv(s, ack, 4, 0) != 4) continue;
			uint32_t acked = get32(ack);
			if (acked <= base) continue;		/* duplicate ACK */
			uint32_t last = acked - 1;
			if (!retransmitted[last % MAXWIN]) {	/* Karn: only time packets sent once */
				double r = now() - sent_at[last % MAXWIN];
				if (srtt == 0) { srtt = r; rttvar = r / 2; }
				else { rttvar = 0.75 * rttvar + 0.25 * (srtt > r ? srtt - r : r - srtt); srtt = 0.875 * srtt + 0.125 * r; }
				rto = srtt + 4 * rttvar;
				if (rto < MIN_RTO) rto = MIN_RTO;
			}
			for (uint32_t q = base; q < acked; q++) { sent_at[q % MAXWIN] = 0; retransmitted[q % MAXWIN] = 0; }
			base = acked;
			timer = now() + rto;
		} else if (now() >= timer) {		/* timeout: go back to base and resend the window */
			timeouts++;
			rto *= 2;
			if (rto > 2) rto = 2;
			for (uint32_t q = base; q < next; q++) retransmitted[q % MAXWIN] = 1;
			next = base;
			timer = now() + rto;
		}
	}
	double t = now() - start;
	printf("window %4d: %ld bytes in %.2f s = %7.1f kB/s, %ld packets sent for %u (%.1f%% extra), %ld timeouts, srtt %.1f ms\n",
	       win, total, t, total / t / 1000, sends, npkts, 100.0 * (sends - npkts) / npkts, timeouts, srtt * 1000);
	printf("sender hash %016llx\n", (unsigned long long)hash);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 3 && !strcmp(argv[1], "recv")) return receiver(atoi(argv[2]));
	if (argc == 6 && !strcmp(argv[1], "send")) {
		int w = atoi(argv[5]);
		return sender(argv[2], atoi(argv[3]), atol(argv[4]), w < 1 ? 1 : w > MAXWIN ? MAXWIN : w);
	}
	fprintf(stderr, "usage: rudp recv PORT | rudp send HOST PORT BYTES WINDOW\n");
	return 2;
}
