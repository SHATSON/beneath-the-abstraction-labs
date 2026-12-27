// xdp_lb.c - a stateless layer-4 load balancer in XDP, in two programs:
//   lb_in  (on the client-facing interface): TCP to VIP:80 is sent to a backend chosen by a hash
//          of the flow's addresses and ports; destination IP and MACs are rewritten, the IP and
//          TCP checksums are patched, and the packet is redirected to that backend's interface.
//   lb_out (on each backend-facing interface): replies from a backend's port 80 get the VIP back
//          as their source address and are redirected to the client-facing interface.
// Everything else is passed to the kernel. Maps are filled from user space with bpftool.
// Build: clang -O2 -g -target bpf -I/usr/include/$(uname -m)-linux-gnu -c xdp_lb.c -o xdp_lb.o
#include <linux/bpf.h>
#include <linux/if_ether.h>
#include <linux/in.h>
#include <linux/ip.h>
#include <linux/tcp.h>
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_endian.h>

#define MAX_BACKENDS 8

struct backend {
    __u32 ip;               // network byte order
    unsigned char mac[6];   // the backend's MAC
    unsigned char lbmac[6]; // our MAC on the backend's link
    __u32 port;             // slot in the "ports" devmap: the backend's link
};

struct config {
    __u32 vip;              // network byte order
    __u32 nbackends;
    unsigned char client_gw_mac[6];  // MAC to send replies to (the client side)
    unsigned char lb_front_mac[6];   // our MAC on the client side
    __u32 front_port;       // slot in "ports" for the client-facing interface
};

struct { __uint(type, BPF_MAP_TYPE_ARRAY); __uint(max_entries, 1);
         __type(key, __u32); __type(value, struct config); } cfg SEC(".maps");
struct { __uint(type, BPF_MAP_TYPE_ARRAY); __uint(max_entries, MAX_BACKENDS);
         __type(key, __u32); __type(value, struct backend); } backends SEC(".maps");
struct { __uint(type, BPF_MAP_TYPE_DEVMAP); __uint(max_entries, MAX_BACKENDS + 1);
         __type(key, __u32); __type(value, __u32); } ports SEC(".maps");
struct { __uint(type, BPF_MAP_TYPE_PERCPU_ARRAY); __uint(max_entries, MAX_BACKENDS);
         __type(key, __u32); __type(value, __u64); } hits SEC(".maps");

// One's-complement helpers (RFC 1624): replace a 32-bit field covered by a checksum.
static __always_inline __u16 fold(__u32 s) {
    s = (s & 0xffff) + (s >> 16);
    return (__u16)((s & 0xffff) + (s >> 16));
}
static __always_inline void csum_replace4(__u16 *sum, __u32 from, __u32 to) {
    __u32 s = (__u16)~*sum;
    s += (__u16)~(from & 0xffff) + (__u16)~(from >> 16);
    s += (to & 0xffff) + (to >> 16);
    *sum = ~fold(s);
}

// Parse Ethernet + IPv4 + TCP; return 0 and set the pointers if the packet is plain TCP/IPv4.
static __always_inline int parse(struct xdp_md *ctx, struct ethhdr **eth, struct iphdr **ip,
                                 struct tcphdr **tcp) {
    void *data = (void *)(long)ctx->data, *end = (void *)(long)ctx->data_end;
    *eth = data;
    if ((void *)(*eth + 1) > end || (*eth)->h_proto != bpf_htons(ETH_P_IP)) return -1;
    *ip = (void *)(*eth + 1);
    if ((void *)(*ip + 1) > end || (*ip)->protocol != IPPROTO_TCP || (*ip)->ihl != 5) return -1;
    *tcp = (void *)(*ip + 1);
    if ((void *)(*tcp + 1) > end) return -1;
    return 0;
}

SEC("xdp")
int lb_in(struct xdp_md *ctx) {
    struct ethhdr *eth; struct iphdr *ip; struct tcphdr *tcp;
    __u32 zero = 0;
    if (parse(ctx, &eth, &ip, &tcp)) return XDP_PASS;
    struct config *c = bpf_map_lookup_elem(&cfg, &zero);
    if (!c || ip->daddr != c->vip || tcp->dest != bpf_htons(80) || !c->nbackends) return XDP_PASS;

    // The same flow must always reach the same backend, so hash the 4-tuple, then mix with
    // MurmurHash3's finalizer so that every input bit affects the low bits we take % n of.
    __u32 h = ip->saddr ^ ((__u32)tcp->source << 16 | tcp->dest);
    h ^= h >> 16; h *= 0x85ebca6b;
    h ^= h >> 13; h *= 0xc2b2ae35;
    h ^= h >> 16;
    __u32 slot = h % c->nbackends;
    struct backend *be = bpf_map_lookup_elem(&backends, &slot);
    if (!be) return XDP_PASS;
    __u64 *n = bpf_map_lookup_elem(&hits, &slot);
    if (n) (*n)++;

    csum_replace4(&ip->check, ip->daddr, be->ip);    // the IP header checksum covers daddr
    csum_replace4(&tcp->check, ip->daddr, be->ip);   // so does TCP's, via the pseudo-header
    ip->daddr = be->ip;
    __builtin_memcpy(eth->h_dest, be->mac, 6);
    __builtin_memcpy(eth->h_source, be->lbmac, 6);
    return bpf_redirect_map(&ports, be->port, XDP_PASS);
}

SEC("xdp")
int lb_out(struct xdp_md *ctx) {
    struct ethhdr *eth; struct iphdr *ip; struct tcphdr *tcp;
    __u32 zero = 0;
    if (parse(ctx, &eth, &ip, &tcp)) return XDP_PASS;
    struct config *c = bpf_map_lookup_elem(&cfg, &zero);
    if (!c || tcp->source != bpf_htons(80)) return XDP_PASS;
    csum_replace4(&ip->check, ip->saddr, c->vip);
    csum_replace4(&tcp->check, ip->saddr, c->vip);
    ip->saddr = c->vip;
    __builtin_memcpy(eth->h_dest, c->client_gw_mac, 6);
    __builtin_memcpy(eth->h_source, c->lb_front_mac, 6);
    return bpf_redirect_map(&ports, c->front_port, XDP_PASS);
}

char LICENSE[] SEC("license") = "GPL";
