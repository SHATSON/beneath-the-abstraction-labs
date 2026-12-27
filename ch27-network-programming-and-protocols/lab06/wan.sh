#!/bin/sh
# wan.sh - hosts a (10.0.0.1) and b (10.0.0.2) on one subnet, with namespace m in the middle
# running linkemu between m-a and m-b. Offloads are turned off so that frames stay MTU-sized.
# Usage: sudo ./wan.sh up DELAY_MS LOSS_PERCENT RATE_MBIT QUEUE_PACKETS | down
set -e
if [ "$1" = down ]; then
	pkill linkemu 2>/dev/null || true
	for ns in a b m; do ip netns del $ns 2>/dev/null || true; done
	exit 0
fi
for ns in a b m; do ip netns add $ns; ip -n $ns link set lo up; done
ip link add veth-a type veth peer name m-a
ip link add veth-b type veth peer name m-b
ip link set veth-a netns a; ip link set m-a netns m
ip link set veth-b netns b; ip link set m-b netns m
ip -n a addr add 10.0.0.1/24 dev veth-a
ip -n b addr add 10.0.0.2/24 dev veth-b
for pair in a:veth-a b:veth-b m:m-a m:m-b; do
	ns=${pair%%:*}; dev=${pair#*:}
	ip netns exec $ns ethtool -K $dev tso off gso off gro off tx off rx off >/dev/null 2>&1 || true
	ip -n $ns link set $dev up
done
ip netns exec m "$(dirname "$0")/linkemu/linkemu" m-a m-b "$2" "$3" "$4" "$5" 2>/tmp/linkemu.log &
sleep 0.5
