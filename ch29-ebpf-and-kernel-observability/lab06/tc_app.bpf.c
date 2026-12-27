// tc_app.bpf.c - a tc egress classifier that accounts traffic per application and tags it.
// "Application" = the cgroup v2 the sending socket belongs to. For each packet: add its length
// to a per-cgroup counter, and if the cgroup is in the "dscp" map, rewrite the IPv4 DSCP field
// so that the network can see which application sent it. Always lets the packet through.
#include <linux/bpf.h>
#include <linux/pkt_cls.h>
#include <linux/if_ether.h>
#include <linux/ip.h>
#include <linux/in.h>
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_endian.h>

struct counters { __u64 packets, bytes; };

struct {
    __uint(type, BPF_MAP_TYPE_HASH);
    __uint(max_entries, 1024);
    __type(key, __u64);                 // cgroup id
    __type(value, struct counters);
} traffic SEC(".maps");

struct {
    __uint(type, BPF_MAP_TYPE_HASH);
    __uint(max_entries, 64);
    __type(key, __u64);                 // cgroup id
    __type(value, __u8);                // DSCP value (0..63) to stamp on its packets
} dscp SEC(".maps");

SEC("tc")
int tag_and_count(struct __sk_buff *skb) {
    __u64 cg = bpf_skb_cgroup_id(skb);  // the cgroup of the socket that sent this packet
    struct counters *c = bpf_map_lookup_elem(&traffic, &cg);
    if (c) {
        __sync_fetch_and_add(&c->packets, 1);
        __sync_fetch_and_add(&c->bytes, skb->len);
    } else {
        struct counters init = {1, skb->len};
        bpf_map_update_elem(&traffic, &cg, &init, BPF_NOEXIST);
    }
    __u8 *d = bpf_map_lookup_elem(&dscp, &cg);
    if (!d || skb->protocol != bpf_htons(ETH_P_IP))
        return TC_ACT_OK;
    void *data = (void *)(long)skb->data, *end = (void *)(long)skb->data_end;
    struct iphdr *ip = data + sizeof(struct ethhdr);
    if ((void *)(ip + 1) > end)
        return TC_ACT_OK;
    __u8 old_tos = ip->tos, new_tos = (*d << 2) | (old_tos & 3);   // keep the ECN bits
    if (old_tos == new_tos)
        return TC_ACT_OK;
    // tos is the low byte of the first 16-bit word; patch the IP checksum for that word.
    __u16 oldw = bpf_htons((ip->version << 12) | (ip->ihl << 8) | old_tos);
    __u16 neww = bpf_htons((ip->version << 12) | (ip->ihl << 8) | new_tos);
    bpf_l3_csum_replace(skb, ETH_HLEN + offsetof(struct iphdr, check), oldw, neww, 2);
    bpf_skb_store_bytes(skb, ETH_HLEN + offsetof(struct iphdr, tos), &new_tos, 1, 0);
    return TC_ACT_OK;
}

char LICENSE[] SEC("license") = "GPL";
