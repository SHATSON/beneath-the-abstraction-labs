#!/bin/sh
# rxrun.sh - receiver in b pinned to CPU 1, generator in a pinned to CPU 0, 3 s of traffic.
# Usage: sudo ./rxrun.sh udp|skb|drv [count|reflect] [spin]
cd "$(dirname "$0")"
MAC=$(ip netns exec b cat /sys/class/net/veth-b/address)
case $1 in
  udp) R="./udp_count 9 6 $3" ;;
  *) R="./xsk_count veth-b 6 $1 ${2:-count} $3" ;;
esac
ip netns exec b ip link set dev veth-b xdpgeneric off 2>/dev/null; ip netns exec b ip link set dev veth-b xdp off 2>/dev/null
ip netns exec b taskset -c 1 $R 2>&1 | grep -vE "^lib(bpf|xdp)" &
sleep 1.5
ip netns exec a taskset -c 0 ../lab08/blast raw 10.0.0.2 3 32 veth-a "$MAC"
wait
