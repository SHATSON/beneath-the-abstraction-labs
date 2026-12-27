// xdp_count.c - an XDP program that counts packets per action and drops UDP to port 9.
// Everything else is passed to the normal stack. Counters live in a per-CPU array map:
// index 0 = dropped, 1 = passed.
// Build: clang -O2 -g -target bpf -I/usr/include/$(uname -m)-linux-gnu -c xdp_count.c -o xdp_count.o
#include <linux/bpf.h>
#include <linux/if_ether.h>
#include <linux/in.h>
#include <linux/ip.h>
#include <linux/udp.h>
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_endian.h>

struct {
    __uint(type, BPF_MAP_TYPE_PERCPU_ARRAY);
    __uint(max_entries, 2);
    __type(key, __u32);
    __type(value, __u64);
} counts SEC(".maps");

static __always_inline int count(__u32 idx, int action) {
    __u64 *c = bpf_map_lookup_elem(&counts, &idx);
    if (c)
        (*c)++;                     // per-CPU slot: no atomic needed
    return action;
}

SEC("xdp")
int xdp_count(struct xdp_md *ctx) {
    void *data = (void *)(long)ctx->data, *end = (void *)(long)ctx->data_end;
    struct ethhdr *eth = data;
    if ((void *)(eth + 1) > end || eth->h_proto != bpf_htons(ETH_P_IP))
        return count(1, XDP_PASS);
    struct iphdr *ip = (void *)(eth + 1);
    if ((void *)(ip + 1) > end || ip->protocol != IPPROTO_UDP)
        return count(1, XDP_PASS);
    struct udphdr *udp = (void *)ip + ip->ihl * 4;
    if ((void *)(udp + 1) > end)
        return count(1, XDP_PASS);
    if (udp->dest == bpf_htons(9))
        return count(0, XDP_DROP);
    return count(1, XDP_PASS);
}

char LICENSE[] SEC("license") = "GPL";
