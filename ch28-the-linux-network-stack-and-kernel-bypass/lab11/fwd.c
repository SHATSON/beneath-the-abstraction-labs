/* fwd.c - a minimal DPDK L2 forwarder: every packet received on port 0 is sent out of port 1
 * with its destination MAC address replaced (and its source set to port 1's address).
 * Polls in a loop on one core; prints the forwarding rate once a second.
 * Build: gcc -O2 -Wall -o fwd fwd.c $(pkg-config --cflags --libs libdpdk)
 * Usage: fwd EAL-OPTIONS -- DSTMAC SECS
 *   e.g. fwd -l 1 --vdev=net_af_packet0,iface=veth-b --vdev=net_af_packet1,iface=veth-bc \
 *            -- 02:00:00:00:00:01 5 */
#include <rte_eal.h>
#include <rte_ethdev.h>
#include <rte_ether.h>
#include <rte_cycles.h>
#include <rte_mbuf.h>
#include <stdio.h>
#include <stdlib.h>

#define BURST 32
#define NB_MBUF 8191
#define RING 1024

static int port_init(uint16_t port, struct rte_mempool *pool) {
    struct rte_eth_conf conf = {0};
    int r = rte_eth_dev_configure(port, 1, 1, &conf);
    if (r) return r;
    if ((r = rte_eth_rx_queue_setup(port, 0, RING, rte_eth_dev_socket_id(port), NULL, pool))) return r;
    if ((r = rte_eth_tx_queue_setup(port, 0, RING, rte_eth_dev_socket_id(port), NULL))) return r;
    if ((r = rte_eth_dev_start(port))) return r;
    rte_eth_promiscuous_enable(port);
    return 0;
}

int main(int argc, char **argv) {
    int n = rte_eal_init(argc, argv);                 /* consumes the EAL options before "--" */
    if (n < 0) rte_exit(EXIT_FAILURE, "EAL init failed\n");
    argc -= n; argv += n;
    if (argc < 3) rte_exit(EXIT_FAILURE, "usage: fwd EAL-OPTIONS -- DSTMAC SECS\n");
    struct rte_ether_addr dst, src;
    if (rte_ether_unformat_addr(argv[1], &dst)) rte_exit(EXIT_FAILURE, "bad MAC %s\n", argv[1]);
    double secs = atof(argv[2]);
    if (rte_eth_dev_count_avail() < 2) rte_exit(EXIT_FAILURE, "need two ports\n");

    struct rte_mempool *pool = rte_pktmbuf_pool_create("mbufs", NB_MBUF, 256, 0,
                                                       RTE_MBUF_DEFAULT_BUF_SIZE, rte_socket_id());
    if (!pool) rte_exit(EXIT_FAILURE, "mempool: %s\n", rte_strerror(rte_errno));
    for (uint16_t p = 0; p < 2; p++)
        if (port_init(p, pool)) rte_exit(EXIT_FAILURE, "port %u init failed\n", p);
    rte_eth_macaddr_get(1, &src);

    uint64_t hz = rte_get_tsc_hz(), start = rte_rdtsc(), next = start + hz;
    uint64_t fwd = 0, dropped = 0, last = 0, polls = 0, empty = 0;
    struct rte_mbuf *bufs[BURST];
    while (rte_rdtsc() - start < secs * hz) {
        uint16_t nrx = rte_eth_rx_burst(0, 0, bufs, BURST);
        polls++;
        if (!nrx) { empty++; goto tick; }
        for (uint16_t i = 0; i < nrx; i++) {
            struct rte_ether_hdr *eh = rte_pktmbuf_mtod(bufs[i], struct rte_ether_hdr *);
            eh->dst_addr = dst;
            eh->src_addr = src;
        }
        uint16_t ntx = rte_eth_tx_burst(1, 0, bufs, nrx);
        for (uint16_t i = ntx; i < nrx; i++) rte_pktmbuf_free(bufs[i]);   /* TX ring full */
        fwd += ntx;
        dropped += nrx - ntx;
    tick:
        if (rte_rdtsc() >= next) {
            printf("  %.2f Mpps forwarded\n", (fwd - last) / 1e6);
            last = fwd;
            next += hz;
        }
    }
    struct rte_eth_stats st;
    rte_eth_stats_get(0, &st);
    printf("forwarded %lu, dropped at TX %lu; port 0: ipackets %lu, imissed %lu; polls %lu (%.0f%% empty)\n",
           fwd, dropped, st.ipackets, st.imissed, polls, 100.0 * empty / polls);
    for (uint16_t p = 0; p < 2; p++) { rte_eth_dev_stop(p); rte_eth_dev_close(p); }
    rte_eal_cleanup();
    return 0;
}
