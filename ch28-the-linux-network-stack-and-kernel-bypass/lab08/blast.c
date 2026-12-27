/* blast.c - a small packet generator, for when pktgen isn't available.
 * Sends minimum-size UDP packets to DST:9 as fast as it can for SECS seconds, in one of four modes:
 *   send     one sendto() system call per packet, through a UDP socket
 *   mmsg     sendmmsg() with BATCH packets per call, through a UDP socket
 *   cmmsg    the same, but the socket is connect()ed to DST first
 *   raw      sendmmsg() of complete Ethernet frames on an AF_PACKET socket with PACKET_QDISC_BYPASS
 *            (needs the interface name and the destination MAC address)
 * Build: gcc -O2 -Wall -o blast blast.c
 * Usage: blast send|mmsg|cmmsg DST SECS [BATCH]
 *        blast raw  DST SECS BATCH IFNAME DSTMAC
 * Prints the packets sent and the rate. Count what arrives at the receiver separately. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define MAXB 256
#define PAYLOAD 18                        /* 14 + 20 + 8 + 18 = 60 bytes, the Ethernet minimum */

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static unsigned short csum(const void *p, int len) {   /* the Internet checksum (RFC 1071) */
    const unsigned short *w = p;
    unsigned long s = 0;
    for (; len > 1; len -= 2) s += *w++;
    if (len) s += *(const unsigned char *)w;
    while (s >> 16) s = (s & 0xffff) + (s >> 16);
    return ~s;
}

/* Build a complete frame from the interface's own MAC and address to dstmac/dst:9. */
static int build_frame(unsigned char *f, int fd, const char *ifname, const char *dstmac,
                       struct in_addr dst) {
    struct ifreq ifr = {0};
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);
    if (ioctl(fd, SIOCGIFHWADDR, &ifr) < 0) { perror("SIOCGIFHWADDR"); return -1; }
    struct ether_header *eh = (void *)f;
    memcpy(eh->ether_shost, ifr.ifr_hwaddr.sa_data, 6);
    if (sscanf(dstmac, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &eh->ether_dhost[0], &eh->ether_dhost[1],
               &eh->ether_dhost[2], &eh->ether_dhost[3], &eh->ether_dhost[4], &eh->ether_dhost[5]) != 6) {
        fprintf(stderr, "bad MAC address %s\n", dstmac);
        return -1;
    }
    eh->ether_type = htons(ETHERTYPE_IP);
    int sfd = socket(AF_INET, SOCK_DGRAM, 0);        /* find the interface's IPv4 address */
    if (ioctl(sfd, SIOCGIFADDR, &ifr) < 0) { perror("SIOCGIFADDR"); return -1; }
    close(sfd);
    struct iphdr *ip = (void *)(f + 14);
    ip->version = 4; ip->ihl = 5; ip->ttl = 64; ip->protocol = IPPROTO_UDP;
    ip->tot_len = htons(20 + 8 + PAYLOAD);
    ip->saddr = ((struct sockaddr_in *)&ifr.ifr_addr)->sin_addr.s_addr;
    ip->daddr = dst.s_addr;
    ip->check = csum(ip, 20);
    struct udphdr *u = (void *)(f + 34);
    u->source = htons(40000); u->dest = htons(9); u->len = htons(8 + PAYLOAD);
    u->check = 0;                                    /* 0 = no checksum, legal for UDP over IPv4 */
    return 14 + 20 + 8 + PAYLOAD;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: see the comment at the top of blast.c\n"); return 2; }
    const char *mode = argv[1];
    double secs = atof(argv[3]);
    int batch = argc > 4 ? atoi(argv[4]) : 1;
    if (batch < 1 || batch > MAXB) { fprintf(stderr, "BATCH must be 1..%d\n", MAXB); return 2; }
    struct in_addr dst;
    if (inet_pton(AF_INET, argv[2], &dst) != 1) { fprintf(stderr, "bad address\n"); return 2; }

    static unsigned char buf[64];
    int fd, len;
    struct sockaddr_in sin = {.sin_family = AF_INET, .sin_port = htons(9), .sin_addr = dst};
    struct sockaddr_ll sll = {0};
    void *to; socklen_t tolen;
    if (!strcmp(mode, "raw")) {
        if (argc < 7) { fprintf(stderr, "raw needs IFNAME and DSTMAC\n"); return 2; }
        fd = socket(AF_PACKET, SOCK_RAW, 0);         /* protocol 0: send only, receive nothing */
        if (fd < 0) { perror("socket"); return 1; }
        int one = 1;
        if (setsockopt(fd, SOL_PACKET, PACKET_QDISC_BYPASS, &one, sizeof one) < 0)
            perror("PACKET_QDISC_BYPASS");
        if ((len = build_frame(buf, fd, argv[5], argv[6], dst)) < 0) return 1;
        sll.sll_family = AF_PACKET; sll.sll_ifindex = if_nametoindex(argv[5]); sll.sll_halen = 6;
        memcpy(sll.sll_addr, buf, 6);
        to = &sll; tolen = sizeof sll;
    } else {
        fd = socket(AF_INET, SOCK_DGRAM, 0);
        if (fd < 0) { perror("socket"); return 1; }
        len = PAYLOAD;
        to = &sin; tolen = sizeof sin;
        if (!strcmp(mode, "cmmsg")) {               /* a connected socket remembers its route */
            if (connect(fd, (struct sockaddr *)&sin, sizeof sin) < 0) { perror("connect"); return 1; }
            to = NULL; tolen = 0;
        }
    }

    struct mmsghdr msgs[MAXB];
    struct iovec iov[MAXB];
    for (int i = 0; i < batch; i++) {
        iov[i] = (struct iovec){buf, len};
        msgs[i] = (struct mmsghdr){.msg_hdr = {.msg_name = to, .msg_namelen = tolen,
                                               .msg_iov = &iov[i], .msg_iovlen = 1}};
    }
    long sent = 0, errors = 0, calls = 0;
    double t0 = now(), t1 = t0;
    while (t1 - t0 < secs) {
        for (int k = 0; k < 64; k++) {              /* check the clock every 64 calls */
            int r;
            if (!strcmp(mode, "send")) r = sendto(fd, buf, len, 0, to, tolen) == len;
            else r = sendmmsg(fd, msgs, batch, 0);
            calls++;
            if (r > 0) sent += r; else errors++;
        }
        t1 = now();
    }
    printf("%-4s batch %3d: %ld packets in %.2f s = %.2f Mpps (%ld calls, %ld failed)\n",
           mode, batch, sent, t1 - t0, sent / (t1 - t0) / 1e6, calls, errors);
    return 0;
}
