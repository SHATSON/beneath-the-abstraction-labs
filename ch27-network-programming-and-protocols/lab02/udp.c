/* udp.c - a UDP echo server and client.
 *   ./udp server PORT           echo every datagram back to its sender
 *   ./udp client HOST PORT N    send the first N of a list of datagram sizes, read the echoes */
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void die(const char *m) { perror(m); exit(1); }

int main(int argc, char **argv)
{
	if (argc >= 3 && !strcmp(argv[1], "server")) {
		/* AF_UNSPEC + AI_PASSIVE: the wildcard addresses of every family this host supports.
		 * Try each in turn; a host without IPv6 makes socket(AF_INET6, ...) fail. */
		struct addrinfo hints = { .ai_family = AF_UNSPEC, .ai_socktype = SOCK_DGRAM, .ai_flags = AI_PASSIVE }, *res, *ai;
		int e = getaddrinfo(NULL, argv[2], &hints, &res), s = -1;
		if (e) { fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(e)); return 1; }
		for (ai = res; ai; ai = ai->ai_next) {
			s = socket(ai->ai_family, ai->ai_socktype, 0);
			if (s < 0) { perror("socket"); continue; }
			if (bind(s, ai->ai_addr, ai->ai_addrlen) == 0) break;
			perror("bind");
			close(s); s = -1;
		}
		if (s < 0) return 1;
		freeaddrinfo(res);
		char buf[2048];
		for (;;) {
			struct sockaddr_storage peer; socklen_t pl = sizeof peer;
			ssize_t n = recvfrom(s, buf, sizeof buf, MSG_TRUNC, (struct sockaddr *)&peer, &pl);
			if (n < 0) die("recvfrom");
			char host[64], port[8];
			getnameinfo((struct sockaddr *)&peer, pl, host, sizeof host, port, sizeof port, NI_NUMERICHOST | NI_NUMERICSERV);
			printf("server: %zd bytes from %s port %s%s\n", n, host, port, n > (ssize_t)sizeof buf ? " (TRUNCATED)" : "");
			fflush(stdout);
			sendto(s, buf, n > (ssize_t)sizeof buf ? sizeof buf : (size_t)n, 0, (struct sockaddr *)&peer, pl);
		}
	}
	if (argc >= 5 && !strcmp(argv[1], "client")) {
		struct addrinfo hints = { .ai_socktype = SOCK_DGRAM }, *ai;
		int e = getaddrinfo(argv[2], argv[3], &hints, &ai);
		if (e) { fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(e)); return 1; }
		int s = socket(ai->ai_family, ai->ai_socktype, 0);
		if (s < 0) die("socket");
		if (connect(s, ai->ai_addr, ai->ai_addrlen) < 0) die("connect");	/* fixes the peer; no packet is sent */
		struct timeval tv = { 1, 0 };
		setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
		int count = atoi(argv[4]);
		static char out[70000], in[70000];
		static const size_t sizes[] = { 100, 300, 900, 2700, 8100, 24300, 65507, 65508 };
		for (int i = 0; i < count && i < 8; i++) {
			size_t size = sizes[i];
			memset(out, 'a' + i, size);
			ssize_t w = send(s, out, size, 0);
			if (w < 0) { printf("client: send %zu bytes: ", size); fflush(stdout); perror(""); continue; }
			ssize_t r = recv(s, in, sizeof in, 0);
			if (r < 0) { printf("client: sent %zu, no reply: ", size); fflush(stdout); perror(""); continue; }
			printf("client: sent %zu, got %zd back%s\n", size, r, r == (ssize_t)size && !memcmp(in, out, r) ? "" : " (DIFFERENT)");
		}
		return 0;
	}
	fprintf(stderr, "usage: udp server PORT | udp client HOST PORT N\n");
	return 2;
}
