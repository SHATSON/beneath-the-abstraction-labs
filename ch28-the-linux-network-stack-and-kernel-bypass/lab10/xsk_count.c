/* xsk_count.c - receive packets into user space with an AF_XDP socket and count them.
 * Binds to queue 0 of IFNAME; libxdp loads a small XDP program that redirects every packet on
 * that queue into the socket. Optionally "reflects" each packet back out of the same
 * interface (swapping MAC addresses, IP addresses and UDP ports), which exercises the TX ring.
 * Build: gcc -O2 -Wall -o xsk_count xsk_count.c -lxdp -lbpf
 * Usage: xsk_count IFNAME SECS [skb|drv] [count|reflect] [spin]
 *   skb = generic XDP + copy mode, drv = native XDP + copy mode (default skb)
 *   spin = never sleep in poll(); check the RX ring in a loop (uses a whole CPU) */
#include <arpa/inet.h>
#include <linux/if_link.h>
#include <linux/if_ether.h>
#include <linux/ip.h>
#include <linux/udp.h>
#include <net/if.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <xdp/xsk.h>

#define NFRAMES 4096
#define FSIZE   XSK_UMEM__DEFAULT_FRAME_SIZE     /* 4096 bytes per frame */
#define BATCH   64

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

/* Turn a packet around: swap Ethernet, IPv4 and UDP source and destination. The checksums
 * stay valid because swapping fields doesn't change a one's-complement sum. */
static void reflect(unsigned char *p, unsigned len) {
    if (len < sizeof(struct ethhdr) + sizeof(struct iphdr) + sizeof(struct udphdr)) return;
    struct ethhdr *e = (void *)p;
    unsigned char m[ETH_ALEN];
    memcpy(m, e->h_dest, ETH_ALEN); memcpy(e->h_dest, e->h_source, ETH_ALEN); memcpy(e->h_source, m, ETH_ALEN);
    struct iphdr *ip = (void *)(e + 1);
    __u32 a = ip->saddr; ip->saddr = ip->daddr; ip->daddr = a;
    struct udphdr *u = (void *)ip + ip->ihl * 4;
    __u16 s = u->source; u->source = u->dest; u->dest = s;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: xsk_count IFNAME SECS [skb|drv] [count|reflect] [spin]\n"); return 2; }
    const char *ifname = argv[1];
    double secs = atof(argv[2]);
    int drv = argc > 3 && !strcmp(argv[3], "drv");
    int refl = argc > 4 && !strcmp(argv[4], "reflect");
    int spin = argc > 5 && !strcmp(argv[5], "spin");

    /* 1. The UMEM: one memory area shared by the kernel and us, cut into frames. */
    void *area = mmap(NULL, (size_t)NFRAMES * FSIZE, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (area == MAP_FAILED) { perror("mmap"); return 1; }
    /* Zero these: libxdp 1.4.2's xsk_umem__create leaves fill.cached_prod unset (see the text). */
    struct xsk_ring_prod fill = {0}, tx = {0};
    struct xsk_ring_cons comp = {0}, rx = {0};
    struct xsk_umem *umem;
    int err = xsk_umem__create(&umem, area, (size_t)NFRAMES * FSIZE, &fill, &comp, NULL);
    if (err) { fprintf(stderr, "xsk_umem__create: %s\n", strerror(-err)); return 1; }

    /* 2. The socket, bound to queue 0. Copy mode: veth can't do zero-copy. */
    struct xsk_socket_config cfg = {
        .rx_size = XSK_RING_CONS__DEFAULT_NUM_DESCS,
        .tx_size = XSK_RING_PROD__DEFAULT_NUM_DESCS,
        .xdp_flags = drv ? XDP_FLAGS_DRV_MODE : XDP_FLAGS_SKB_MODE,
        .bind_flags = XDP_COPY,
    };
    struct xsk_socket *xsk;
    err = xsk_socket__create(&xsk, ifname, 0, umem, &rx, &tx, &cfg);
    if (err) { fprintf(stderr, "xsk_socket__create: %s\n", strerror(-err)); return 1; }

    /* 3. Give the kernel frames to fill with received packets: as many as the fill ring holds
     *    (2048 by default, half the UMEM). A reflected packet is sent from the frame it arrived in. */
    __u32 idx;
    unsigned half = NFRAMES / 2;
    if (xsk_ring_prod__reserve(&fill, half, &idx) != half) { fprintf(stderr, "fill reserve\n"); return 1; }
    for (unsigned i = 0; i < half; i++) *xsk_ring_prod__fill_addr(&fill, idx + i) = (__u64)i * FSIZE;
    xsk_ring_prod__submit(&fill, half);

    long pkts = 0, bytes = 0, sent = 0;
    double t0 = now(), t1 = t0, first = 0, last = 0;   /* first/last: when packets arrived */
    struct pollfd pfd = {.fd = xsk_socket__fd(xsk), .events = POLLIN};
    while (t1 - t0 < secs) {
        unsigned n = xsk_ring_cons__peek(&rx, BATCH, &idx);
        if (!n) {
            if (!spin) poll(&pfd, 1, 100);          /* sleep until packets arrive */
            t1 = now();
            continue;
        }
        if (!pkts) first = now();
        __u32 tidx = 0;
        unsigned ntx = refl ? xsk_ring_prod__reserve(&tx, n, &tidx) : 0;
        for (unsigned i = 0; i < n; i++) {
            const struct xdp_desc *d = xsk_ring_cons__rx_desc(&rx, idx + i);
            bytes += d->len;
            if (i < ntx) {                          /* send the same frame back */
                reflect(xsk_umem__get_data(area, d->addr), d->len);
                struct xdp_desc *t = xsk_ring_prod__tx_desc(&tx, tidx + i);
                t->addr = d->addr; t->len = d->len;
            }
        }
        pkts += n;
        if (ntx) {
            xsk_ring_prod__submit(&tx, ntx);
            sendto(xsk_socket__fd(xsk), NULL, 0, MSG_DONTWAIT, NULL, 0);   /* kick TX (copy mode) */
            sent += ntx;
        }
        /* Frames come back to us through the completion ring after TX, or immediately if we
         * didn't transmit them; either way they go back on the fill ring for new packets. */
        unsigned back = n - ntx;
        __u32 cidx, fidx;
        unsigned done = xsk_ring_cons__peek(&comp, NFRAMES, &cidx);
        if (xsk_ring_prod__reserve(&fill, back + done, &fidx) == back + done) {
            unsigned k = 0;
            for (unsigned i = ntx; i < n; i++)          /* frames we didn't send */
                *xsk_ring_prod__fill_addr(&fill, fidx + k++) =
                    xsk_umem__extract_addr(xsk_ring_cons__rx_desc(&rx, idx + i)->addr);
            for (unsigned i = 0; i < done; i++)         /* frames whose TX completed */
                *xsk_ring_prod__fill_addr(&fill, fidx + k++) = *xsk_ring_cons__comp_addr(&comp, cidx + i);
            xsk_ring_prod__submit(&fill, back + done);
            xsk_ring_cons__release(&comp, done);
        }
        xsk_ring_cons__release(&rx, n);   /* only now: the loop above still read these descriptors */
        t1 = last = now();                          /* a vDSO call: about 20 ns */
    }
    printf("AF_XDP %s%s%s: %ld packets, %ld bytes; while traffic flowed (%.2f s): %.2f Mpps\n",
           drv ? "drv" : "skb", refl ? " reflect" : "", spin ? " spin" : "", pkts, bytes, last - first,
           last > first ? pkts / (last - first) / 1e6 : 0);
    if (refl) printf("  reflected %ld\n", sent);
    struct xdp_statistics st;
    socklen_t ol = sizeof st;
    if (!getsockopt(xsk_socket__fd(xsk), SOL_XDP, XDP_STATISTICS, &st, &ol))
        printf("  kernel: rx_dropped %llu, rx_ring_full %llu, rx_fill_ring_empty %llu, tx_invalid %llu\n",
               st.rx_dropped, st.rx_ring_full, st.rx_fill_ring_empty_descs, st.tx_invalid_descs);
    xsk_socket__delete(xsk);
    xsk_umem__delete(umem);
    return 0;
}
