/* udp_count.c - the comparison for xsk_count: receive UDP datagrams on PORT with recvmmsg()
 * through an ordinary socket, count them, and report the rate while traffic flowed.
 * Build: gcc -O2 -Wall -o udp_count udp_count.c
 * Usage: udp_count PORT SECS [spin]     spin = MSG_DONTWAIT in a loop instead of sleeping */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>

#define BATCH 64

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: udp_count PORT SECS\n"); return 2; }
    int spin = argc > 3 && argv[3][0] == 's';
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    int big = 32 << 20;                               /* ask for a 32 MB receive buffer */
    setsockopt(fd, SOL_SOCKET, SO_RCVBUFFORCE, &big, sizeof big);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(atoi(argv[1]))};
    if (bind(fd, (struct sockaddr *)&a, sizeof a) < 0) { perror("bind"); return 1; }
    struct timeval tv = {0, 100000};                  /* wake every 100 ms to check the clock */
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    static char bufs[BATCH][2048];
    struct mmsghdr m[BATCH];
    struct iovec iov[BATCH];
    for (int i = 0; i < BATCH; i++) {
        iov[i] = (struct iovec){bufs[i], sizeof bufs[i]};
        m[i] = (struct mmsghdr){.msg_hdr = {.msg_iov = &iov[i], .msg_iovlen = 1}};
    }
    long pkts = 0;
    double t0 = now(), first = 0, last = 0;
    while (now() - t0 < atof(argv[2])) {
        int n = recvmmsg(fd, m, BATCH, spin ? MSG_DONTWAIT : 0, NULL);
        if (n <= 0) continue;
        if (!pkts) first = now();
        pkts += n;
        last = now();
    }
    printf("UDP socket%s: %ld packets; while traffic flowed (%.2f s): %.2f Mpps\n", spin ? " spin" : "", pkts, last - first,
           last > first ? pkts / (last - first) / 1e6 : 0);
    return 0;
}
