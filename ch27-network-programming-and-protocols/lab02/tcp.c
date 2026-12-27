/* tcp.c - TCP is a byte stream: message boundaries are not preserved.
 *   ./tcp server PORT raw|framed   print what each recv() returns, or reassemble framed messages
 *   ./tcp client HOST PORT raw|framed   send three messages: 5 bytes, 5 bytes, 100000 bytes */
#include <arpa/inet.h>
#include <netdb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void die(const char *m) { perror(m); exit(1); }

/* read exactly n bytes: recv may return fewer than asked for */
static int readn(int fd, void *buf, size_t n)
{
	size_t got = 0;
	while (got < n) {
		ssize_t r = recv(fd, (char *)buf + got, n - got, 0);
		if (r == 0) return 0;			/* peer closed */
		if (r < 0) return -1;
		got += r;
	}
	return 1;
}

/* write all n bytes: send may accept fewer than offered */
static int writen(int fd, const void *buf, size_t n)
{
	size_t done = 0;
	while (done < n) {
		ssize_t w = send(fd, (const char *)buf + done, n - done, MSG_NOSIGNAL);
		if (w < 0) return -1;
		done += w;
	}
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 4 && !strcmp(argv[1], "server")) {
		int framed = !strcmp(argv[3], "framed");
		int ls = socket(AF_INET, SOCK_STREAM, 0), one = 1;
		if (ls < 0) die("socket");
		setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);	/* rebind despite TIME-WAIT */
		struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(atoi(argv[2])) };
		if (bind(ls, (struct sockaddr *)&a, sizeof a) < 0) die("bind");
		if (listen(ls, 16) < 0) die("listen");
		int c = accept(ls, NULL, NULL);
		if (c < 0) die("accept");
		if (!framed) {
			static char buf[65536];
			ssize_t r; long total = 0; int calls = 0;
			while ((r = recv(c, buf, sizeof buf, 0)) > 0) {
				if (calls < 8) printf("recv returned %zd bytes: \"%.12s%s\"\n", r, buf, r > 12 ? "..." : "");
				calls++; total += r;
			}
			printf("%d recv calls, %ld bytes in total\n", calls, total);
		} else {
			uint32_t len;
			int k;
			static char msg[1 << 20];
			while ((k = readn(c, &len, 4)) == 1) {
				len = ntohl(len);
				if (len > sizeof msg) { printf("message of %u bytes is too large\n", len); break; }
				if (readn(c, msg, len) != 1) { printf("truncated message\n"); break; }
				printf("message of %u bytes: \"%.12s%s\"\n", len, msg, len > 12 ? "..." : "");
			}
		}
		close(c);
		return 0;
	}
	if (argc == 5 && !strcmp(argv[1], "client")) {
		int framed = !strcmp(argv[4], "framed");
		struct addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM }, *ai;
		if (getaddrinfo(argv[2], argv[3], &hints, &ai)) { fprintf(stderr, "getaddrinfo failed\n"); return 1; }
		int s = socket(ai->ai_family, ai->ai_socktype, 0);
		if (s < 0 || connect(s, ai->ai_addr, ai->ai_addrlen) < 0) die("connect");
		static char big[100000];
		memset(big, 'z', sizeof big);
		const char *msgs[3] = { "hello", "world", big };
		size_t lens[3] = { 5, 5, sizeof big };
		for (int i = 0; i < 3; i++) {
			if (framed) {
				uint32_t n = htonl(lens[i]);
				if (writen(s, &n, 4) < 0) die("send");
			}
			if (writen(s, msgs[i], lens[i]) < 0) die("send");
		}
		close(s);
		return 0;
	}
	fprintf(stderr, "usage: see the comment at the top\n");
	return 2;
}
