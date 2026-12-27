/* dns.c - a DNS stub resolver from scratch: build a query, send it over UDP, parse the answer.
 * Usage: ./dns SERVER NAME [TYPE]      TYPE = A, NS, CNAME, MX, TXT, AAAA (default A) */
#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>

static const struct { const char *name; int code; } types[] = {
	{ "A", 1 }, { "NS", 2 }, { "CNAME", 5 }, { "MX", 15 }, { "TXT", 16 }, { "AAAA", 28 } };

static const char *type_name(int code)
{
	for (size_t i = 0; i < sizeof types / sizeof types[0]; i++)
		if (types[i].code == code) return types[i].name;
	return "?";
}

/* Encode "www.example.org" as 3www7example3org0. Returns the length, or -1 if a label is longer
 * than 63 bytes or the whole name longer than 255, the limits of RFC 1035. */
static int encode_name(const char *name, uint8_t *out)
{
	int n = 0;
	while (*name) {
		const char *dot = strchr(name, '.');
		size_t len = dot ? (size_t)(dot - name) : strlen(name);
		if (len == 0 || len > 63 || n + len + 2 > 255) return -1;
		out[n++] = len;
		memcpy(out + n, name, len);
		n += len;
		name += len + (dot != NULL);
	}
	out[n++] = 0;
	return n;
}

/* Decode a possibly compressed name starting at msg[*pos]. Moves *pos past the name as it appears
 * at that position. Returns 0 on success, -1 on a malformed name. Every access is bounds-checked,
 * and the number of compression jumps is limited so that a pointer loop can't hang us. */
static int decode_name(const uint8_t *msg, int len, int *pos, char *out, int outsz)
{
	int p = *pos, jumped = 0, jumps = 0, o = 0;
	for (;;) {
		if (p >= len) return -1;
		uint8_t c = msg[p];
		if ((c & 0xc0) == 0xc0) {			/* compression pointer: 14-bit offset */
			if (p + 1 >= len) return -1;
#ifndef NAIVE
			if (++jumps > 16) return -1;	/* a pointer loop would otherwise never end */
#else
			(void)jumps;
#endif
			int target = ((c & 0x3f) << 8) | msg[p + 1];
			if (!jumped) *pos = p + 2;
			jumped = 1;
			p = target;
			continue;
		}
		if (c & 0xc0) return -1;			/* 0x40 and 0x80 are reserved */
		p++;
		if (c == 0) break;
		if (p + c > len || o + c + 2 > outsz) return -1;
		if (o) out[o++] = '.';
		memcpy(out + o, msg + p, c);
		o += c;
		p += c;
	}
	out[o] = 0;
	if (!jumped) *pos = p;
	return 0;
}

static uint16_t get16(const uint8_t *p) { return p[0] << 8 | p[1]; }

int main(int argc, char **argv)
{
	if (argc < 3) { fprintf(stderr, "usage: dns SERVER NAME [TYPE]\n"); return 2; }
	int qtype = 1;
	if (argc > 3)
		for (size_t i = 0; i < sizeof types / sizeof types[0]; i++)
			if (!strcasecmp(argv[3], types[i].name)) qtype = types[i].code;

	/* header: random ID, flags 0x0100 (RD: recursion desired), 1 question */
	uint8_t q[512];
	uint16_t id;
	if (getrandom(&id, sizeof id, 0) != sizeof id) { perror("getrandom"); return 1; }
	q[0] = id >> 8; q[1] = id; q[2] = 0x01; q[3] = 0x00;
	q[4] = 0; q[5] = 1; memset(q + 6, 0, 6);
	int n = encode_name(argv[2], q + 12);
	if (n < 0) { fprintf(stderr, "bad name\n"); return 1; }
	n += 12;
	q[n++] = qtype >> 8; q[n++] = qtype; q[n++] = 0; q[n++] = 1;	/* QTYPE, QCLASS IN */

	int s = socket(AF_INET, SOCK_DGRAM, 0);
	struct sockaddr_in srv = { .sin_family = AF_INET, .sin_port = htons(53) };
	if (inet_pton(AF_INET, argv[1], &srv.sin_addr) != 1) { fprintf(stderr, "bad server address\n"); return 1; }
	struct timeval tv = { 2, 0 };
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	if (connect(s, (struct sockaddr *)&srv, sizeof srv) < 0 || send(s, q, n, 0) != n) { perror("send"); return 1; }

	uint8_t r[4096];
	int len = recv(s, r, sizeof r, 0);
	if (len < 0) { perror("recv"); return 1; }
	if (len < 12 || get16(r) != id) { fprintf(stderr, "short reply or wrong ID\n"); return 1; }
	int flags = get16(r + 2), qd = get16(r + 4), an = get16(r + 6), ns = get16(r + 8), ar = get16(r + 10);
	printf(";; %d bytes, id %u, rcode %d, flags%s%s%s%s, %d answer(s), %d authority, %d additional\n",
	       len, id, flags & 15, flags & 0x400 ? " aa" : "", flags & 0x200 ? " tc" : "",
	       flags & 0x100 ? " rd" : "", flags & 0x80 ? " ra" : "", an, ns, ar);
	if (flags & 0x200) printf(";; truncated: the full answer needs TCP\n");

	int pos = 12;
	char name[256];
	for (int i = 0; i < qd; i++) {				/* skip the echoed question */
		if (decode_name(r, len, &pos, name, sizeof name) < 0 || pos + 4 > len) goto bad;
		pos += 4;
	}
	for (int i = 0; i < an + ns + ar; i++) {
		if (decode_name(r, len, &pos, name, sizeof name) < 0 || pos + 10 > len) goto bad;
		int type = get16(r + pos), ttl = (int)((uint32_t)get16(r + pos + 4) << 16 | get16(r + pos + 6));
		int rdlen = get16(r + pos + 8);
		pos += 10;
		if (pos + rdlen > len) goto bad;
		const char *section = i < an ? "answer" : i < an + ns ? "authority" : "additional";
		printf("%-10s %-24s %6d %-5s ", section, name, ttl, type_name(type));
		char text[256];
		int p = pos;
		if (type == 1 && rdlen == 4) printf("%s", inet_ntop(AF_INET, r + pos, text, sizeof text));
		else if (type == 28 && rdlen == 16) printf("%s", inet_ntop(AF_INET6, r + pos, text, sizeof text));
		else if (type == 2 || type == 5) { if (decode_name(r, len, &p, text, sizeof text) < 0) goto bad; printf("%s", text); }
		else if (type == 15) { p += 2; if (rdlen < 3 || decode_name(r, len, &p, text, sizeof text) < 0) goto bad; printf("%d %s", get16(r + pos), text); }
		else if (type == 16) {
			for (int t = pos; t < pos + rdlen; t += 1 + r[t]) {
				if (t + 1 + r[t] > pos + rdlen) goto bad;	/* a string may not run past its record */
				printf("\"%.*s\" ", r[t], r + t + 1);
			}
		}
		else printf("(%d bytes)", rdlen);
		printf("\n");
		pos += rdlen;
	}
	return 0;
bad:
	fprintf(stderr, "malformed reply\n");
	return 1;
}
