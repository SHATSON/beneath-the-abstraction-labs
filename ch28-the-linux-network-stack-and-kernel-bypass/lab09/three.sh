#!/bin/sh
# three.sh - add a third namespace c behind b, so that b can act as a router:
#   a 10.0.0.1 --veth-a/veth-b-- b (10.0.0.2 | 10.0.1.1) --veth-bc/veth-c-- c 10.0.1.2
# Run after ../twohosts.sh up.  Usage: sudo ./three.sh up | down
ip netns del c 2>/dev/null
[ "$1" = down ] && exit 0
ip netns add c; ip -n c link set lo up
ip link add veth-bc netns b type veth peer name veth-c netns c
ip -n b addr add 10.0.1.1/24 dev veth-bc; ip -n b link set veth-bc up
ip -n c addr add 10.0.1.2/24 dev veth-c; ip -n c link set veth-c up
ip -n a route replace 10.0.1.0/24 via 10.0.0.2
ip -n c route replace 10.0.0.0/24 via 10.0.1.1
ip netns exec b sysctl -q -w net.ipv4.ip_forward=1
# count (and drop) the test traffic as it arrives in c
ip netns exec c nft -f - <<'NFT'
table netdev sink {
    chain in {
        type filter hook ingress device "veth-c" priority 0;
        udp dport 9 counter drop
    }
}
NFT
