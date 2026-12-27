// xdp_fwd.c - forward every IPv4 packet that arrives on this interface out of another one,
// without the kernel's IP stack: rewrite the Ethernet addresses, decrement the TTL (fixing the
// checksum incrementally), and redirect through a device map. Non-IPv4 traffic (ARP) is passed.
//   devmap "out":  key 0 -> the output ifindex
//   array  "macs": key 0 -> { new source MAC, new destination MAC }
// Build: clang -O2 -g -target bpf -I/usr/include/$(uname -m)-linux-gnu -c xdp_fwd.c -o xdp_fwd.o
#include <linux/bpf.h>
#include <linux/if_ether.h>
#include <linux/ip.h>
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_endian.h>

struct macpair { unsigned char src[6], dst[6]; };

struct {
    __uint(type, BPF_MAP_TYPE_DEVMAP);
    __uint(max_entries, 1);
    __type(key, __u32);
    __type(value, __u32);
} out SEC(".maps");

struct {
    __uint(type, BPF_MAP_TYPE_ARRAY);
    __uint(max_entries, 1);
    __type(key, __u32);
    __type(value, struct macpair);
} macs SEC(".maps");

SEC("xdp")
int xdp_fwd(struct xdp_md *ctx) {
    void *data = (void *)(long)ctx->data, *end = (void *)(long)ctx->data_end;
    struct ethhdr *eth = data;
    __u32 zero = 0;
    if ((void *)(eth + 1) > end || eth->h_proto != bpf_htons(ETH_P_IP))
        return XDP_PASS;
    struct iphdr *ip = (void *)(eth + 1);
    if ((void *)(ip + 1) > end || ip->ttl <= 1)
        return XDP_PASS;                        // let the stack send "time exceeded"
    struct macpair *m = bpf_map_lookup_elem(&macs, &zero);
    if (!m)
        return XDP_PASS;
    // TTL is the high byte of a 16-bit word; subtracting 1 from it adds 0x0100 to the
    // one's-complement checksum (RFC 1624), with the end-around carry.
    __u32 sum = ip->check + bpf_htons(0x0100);
    ip->check = sum + (sum >> 16);
    ip->ttl--;
    __builtin_memcpy(eth->h_source, m->src, 6);
    __builtin_memcpy(eth->h_dest, m->dst, 6);
    return bpf_redirect_map(&out, 0, XDP_PASS);   // XDP_PASS if the map slot is empty
}

char LICENSE[] SEC("license") = "GPL";
