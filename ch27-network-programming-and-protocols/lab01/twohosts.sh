#!/bin/sh
# twohosts.sh - two network namespaces, "a" (10.0.0.1) and "b" (10.0.0.2), joined by a veth cable.
# Usage: sudo ./twohosts.sh up | down
set -e
if [ "$1" = down ]; then ip netns del a 2>/dev/null || true; ip netns del b 2>/dev/null || true; exit 0; fi
ip netns add a
ip netns add b
ip link add veth-a type veth peer name veth-b
ip link set veth-a netns a
ip link set veth-b netns b
ip -n a addr add 10.0.0.1/24 dev veth-a
ip -n b addr add 10.0.0.2/24 dev veth-b
for ns in a b; do ip -n $ns link set lo up; done
ip -n a link set veth-a up
ip -n b link set veth-b up
