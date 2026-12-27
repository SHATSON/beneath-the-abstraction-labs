/* tapstack.c - a tiny TCP/IP stack in user space, attached to the kernel through a TAP device.
 * It owns the address 10.9.0.2 and answers ARP, ICMP echo (ping), and TCP on port 7 as an
 * "uppercase echo" server. Anything else to a TCP port gets a reset.
 * Usage: sudo ./tapstack tap0      then: ip addr add 10.9.0.1/24 dev tap0; ip link set tap0 up
 * Limitations, on purpose: IPv4 only, no IP options or fragments, no retransmission timer,
 * a fixed receive window, at most 16 connections. */
#include <arpa/inet.h>
#include <fcntl.h>
#include <linux/if_tun.h>
#include <net/if.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/random.h>
#include <unistd.h>

static const uint8_t my_mac[6] = { 0x02, 0x00, 0x00, 0x00, 0x09, 0x02 };	/* locally administered */
static uint32_t my_ip;
static int tap;

enum state { CLOSED, SYN_RCVD, ESTABLISHED, LAST_ACK };
static const char *state_name[] = { "CLOSED", "SYN-RECEIVED", "ESTABLISHED", "LAST-ACK" };
struct tcb { enum state st; uint32_t rip; uint16_t rport, lport; uint32_t snd_nxt, snd_una, rcv_nxt; uint8_t rmac[6]; };
static struct tcb conns[16];

static uint16_t get16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void put16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v; }
static void put32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

/* the Internet checksum: one's complement of the one's complement sum of 16-bit words */
static uint32_t sum16(const uint8_t *p, int n, uint32_t s)
{
	for (int i = 0; i + 1 < n; i += 2) s += get16(p + i);
	if (n & 1) s += p[n - 1] << 8;
	return s;
}
static uint16_t fold(uint32_t s) { while (s >> 16) s = (s & 0xffff) + (s >> 16); return ~s; }

static void ip_str(uint32_t ip, char *out) { struct in_addr a = { htonl(ip) }; inet_ntop(AF_INET, &a, out, 16); }

/* Wrap an IP payload in IPv4 and Ethernet headers and write the frame to the TAP device. */
static void send_ip(const uint8_t *dmac, uint32_t dst, uint8_t proto, const uint8_t *payload, int len)
{
	uint8_t f[1600];
	memcpy(f, dmac, 6); memcpy(f + 6, my_mac, 6); put16(f + 12, 0x0800);
	uint8_t *ip = f + 14;
	ip[0] = 0x45; ip[1] = 0; put16(ip + 2, 20 + len); put16(ip + 4, 0); put16(ip + 6, 0x4000);	/* DF */
	ip[8] = 64; ip[9] = proto; put16(ip + 10, 0); put32(ip + 12, my_ip); put32(ip + 16, dst);
	put16(ip + 10, fold(sum16(ip, 20, 0)));
	memcpy(ip + 20, payload, len);
	if (write(tap, f, 34 + len) < 0) perror("write");
}

static void send_tcp(struct tcb *c, uint8_t flags, const uint8_t *data, int len)
{
	uint8_t seg[1500];
	int hl = flags & 0x02 ? 24 : 20;			/* a SYN carries the MSS option */
	put16(seg, c->lport); put16(seg + 2, c->rport);
	put32(seg + 4, c->snd_nxt); put32(seg + 8, c->rcv_nxt);
	seg[12] = (hl / 4) << 4; seg[13] = flags; put16(seg + 14, 8192);	/* window */
	put16(seg + 16, 0); put16(seg + 18, 0);
	if (hl == 24) { seg[20] = 2; seg[21] = 4; put16(seg + 22, 1460); }
	memcpy(seg + hl, data, len);
	uint8_t pseudo[12];				/* the checksum also covers parts of the IP header */
	put32(pseudo, my_ip); put32(pseudo + 4, c->rip); pseudo[8] = 0; pseudo[9] = 6; put16(pseudo + 10, hl + len);
	put16(seg + 16, fold(sum16(seg, hl + len, sum16(pseudo, 12, 0))));
	send_ip(c->rmac, c->rip, 6, seg, hl + len);
	c->snd_nxt += len + !!(flags & 0x02) + !!(flags & 0x01);	/* SYN and FIN consume a sequence number */
}

static void tcp_input(const uint8_t *smac, uint32_t src, const uint8_t *t, int len, int iplen_ok)
{
	char ipb[16];
	ip_str(src, ipb);
	if (len < 20 || !iplen_ok) return;
	uint8_t pseudo[12];
	put32(pseudo, src); put32(pseudo + 4, my_ip); pseudo[8] = 0; pseudo[9] = 6; put16(pseudo + 10, len);
	if (fold(sum16(t, len, sum16(pseudo, 12, 0))) != 0) { printf("tcp: bad checksum, dropped\n"); return; }
	uint16_t sport = get16(t), dport = get16(t + 2);
	uint32_t seq = get32(t + 4), ack = get32(t + 8);
	int hl = (t[12] >> 4) * 4, flags = t[13];
	if (hl < 20 || hl > len) return;
	const uint8_t *data = t + hl;
	int dlen = len - hl;

	struct tcb *c = NULL, *free_slot = NULL;
	for (int i = 0; i < 16; i++) {
		if (conns[i].st != CLOSED && conns[i].rip == src && conns[i].rport == sport && conns[i].lport == dport) c = &conns[i];
		if (conns[i].st == CLOSED && !free_slot) free_slot = &conns[i];
	}
	if (!c) {
		if (flags & 0x04) return;			/* never answer a reset with a reset */
		struct tcb tmp = { .rip = src, .rport = sport, .lport = dport };
		memcpy(tmp.rmac, smac, 6);
		if (dport != 7 || !(flags & 0x02) || !free_slot) {	/* closed port: RST */
			printf("tcp: %s:%u -> port %u: no listener, sending RST\n", ipb, sport, dport);
			tmp.snd_nxt = flags & 0x10 ? ack : 0;
			tmp.rcv_nxt = seq + dlen + !!(flags & 0x02) + !!(flags & 0x01);
			send_tcp(&tmp, flags & 0x10 ? 0x04 : 0x14, NULL, 0);
			return;
		}
		uint32_t isn;
		if (getrandom(&isn, sizeof isn, 0) != sizeof isn) isn = 12345;
		*free_slot = tmp;
		c = free_slot;
		c->rcv_nxt = seq + 1; c->snd_nxt = c->snd_una = isn;
		c->st = SYN_RCVD;
		send_tcp(c, 0x12, NULL, 0);			/* SYN+ACK */
		printf("tcp: %s:%u SYN, ISN %u -> %s, sent SYN+ACK with ISN %u\n", ipb, sport, seq, state_name[c->st], isn);
		return;
	}
	if (flags & 0x04) { printf("tcp: %s:%u RST -> CLOSED\n", ipb, sport); c->st = CLOSED; return; }
	if (flags & 0x10) c->snd_una = ack;
	if (c->st == SYN_RCVD && (flags & 0x10) && ack == c->snd_nxt) {
		c->st = ESTABLISHED;
		printf("tcp: %s:%u handshake complete -> ESTABLISHED\n", ipb, sport);
	}
	if (c->st == LAST_ACK && (flags & 0x10) && ack == c->snd_nxt) {
		c->st = CLOSED;
		printf("tcp: %s:%u final ACK -> CLOSED\n", ipb, sport);
		return;
	}
	if (seq != c->rcv_nxt) {				/* out of order or duplicate: just ACK what we have */
		if (dlen || (flags & 0x01)) send_tcp(c, 0x10, NULL, 0);
		return;
	}
	if (dlen && c->st == ESTABLISHED) {
		c->rcv_nxt += dlen;
		uint8_t up[1460];
		for (int i = 0; i < dlen && i < 1460; i++) up[i] = data[i] >= 'a' && data[i] <= 'z' ? data[i] - 32 : data[i];
		send_tcp(c, 0x18, up, dlen);			/* ACK + PSH with the echoed data */
		printf("tcp: %s:%u %d bytes, echoed in upper case\n", ipb, sport, dlen);
	}
	if (flags & 0x01) {					/* FIN: acknowledge it and close our side too */
		c->rcv_nxt++;
		send_tcp(c, 0x11, NULL, 0);			/* FIN + ACK */
		c->st = LAST_ACK;
		printf("tcp: %s:%u FIN -> sent FIN+ACK -> LAST-ACK\n", ipb, sport);
	}
}

int main(int argc, char **argv)
{
	if (argc != 2) { fprintf(stderr, "usage: tapstack TAPNAME\n"); return 2; }
	tap = open("/dev/net/tun", O_RDWR);
	struct ifreq ifr = { .ifr_flags = IFF_TAP | IFF_NO_PI };	/* Ethernet frames, no extra header */
	strncpy(ifr.ifr_name, argv[1], IFNAMSIZ - 1);
	if (tap < 0 || ioctl(tap, TUNSETIFF, &ifr) < 0) { perror("tun"); return 1; }
	my_ip = ntohl(inet_addr("10.9.0.2"));
	printf("stack: listening on %s as 10.9.0.2, MAC 02:00:00:00:09:02\n", ifr.ifr_name);
	fflush(stdout);
	uint8_t f[2048];
	for (;;) {
		int n = read(tap, f, sizeof f);
		if (n < 14) continue;
		uint16_t type = get16(f + 12);
		if (type == 0x0806 && n >= 42) {			/* ARP */
			uint8_t *a = f + 14;
			if (get16(a + 6) == 1 && get32(a + 24) == my_ip) {	/* a request for our address */
				uint8_t r[42];
				memcpy(r, a + 8, 6); memcpy(r + 6, my_mac, 6); put16(r + 12, 0x0806);
				uint8_t *p = r + 14;
				put16(p, 1); put16(p + 2, 0x0800); p[4] = 6; p[5] = 4; put16(p + 6, 2);	/* reply */
				memcpy(p + 8, my_mac, 6); put32(p + 14, my_ip);
				memcpy(p + 18, a + 8, 6); memcpy(p + 24, a + 14, 4);
				if (write(tap, r, 42) < 0) perror("write");
				printf("arp: who-has 10.9.0.2? replied is-at 02:00:00:00:09:02\n");
			}
		} else if (type == 0x0800 && n >= 34) {		/* IPv4 */
			uint8_t *ip = f + 14;
			int ihl = (ip[0] & 15) * 4, total = get16(ip + 2);
			if ((ip[0] >> 4) != 4 || ihl != 20 || total > n - 14 || fold(sum16(ip, 20, 0)) != 0) continue;
			if (get32(ip + 16) != my_ip || (get16(ip + 6) & 0x3fff)) continue;	/* not ours, or a fragment */
			uint32_t src = get32(ip + 12);
			uint8_t *l4 = ip + 20;
			int l4len = total - 20;
			if (ip[9] == 1 && l4len >= 8 && l4[0] == 8) {		/* ICMP echo request */
				uint8_t reply[1500];
				memcpy(reply, l4, l4len);
				reply[0] = 0; put16(reply + 2, 0);			/* type 0: echo reply */
				put16(reply + 2, fold(sum16(reply, l4len, 0)));
				send_ip(f + 6, src, 1, reply, l4len);
				printf("icmp: echo request id %u seq %u, replied\n", get16(l4 + 4), get16(l4 + 6));
			} else if (ip[9] == 6)
				tcp_input(f + 6, src, l4, l4len, l4len >= 20);
		}
		fflush(stdout);
	}
}
