#!/bin/sh
# run.sh - run blast in namespace a and count what arrives at veth-b in namespace b.
# Usage: sudo ./run.sh MODE SECS [BATCH]      (MODE send|mmsg|cmmsg|raw)
cd "$(dirname "$0")"
MAC=$(ip netns exec b cat /sys/class/net/veth-b/address)
rx() { ip netns exec b cat /sys/class/net/veth-b/statistics/rx_packets; }
r0=$(rx)
ip netns exec a ./blast "$1" 10.0.0.2 "$2" "${3:-1}" veth-a "$MAC"
r1=$(rx)
echo "      received at veth-b: $((r1 - r0)) packets = $(echo "scale=2; ($r1 - $r0) / $2 / 1000000" | bc) Mpps"
