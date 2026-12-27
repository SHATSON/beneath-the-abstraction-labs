#!/bin/sh
# fwd-load.sh - attach xdp_fwd to veth-b in b and point it at veth-bc / c's MAC address.
# Usage: sudo ./fwd-load.sh xdp|xdpgeneric|off
B="ip netns exec b"; BT="$B /usr/lib/linux-tools/6.8.0-155-generic/bpftool"
$B ip link set dev veth-b xdp off 2>/dev/null; $B ip link set dev veth-b xdpgeneric off 2>/dev/null
[ "$1" = off ] && exit 0
$B ip link set dev veth-b "$1" obj xdp_fwd.o sec xdp || exit 1
hex() { echo "$1" | sed 's/:/ /g; s/\([0-9a-f][0-9a-f]\)/0x\1/g'; }
SRC=$($B cat /sys/class/net/veth-bc/address); DST=$(ip netns exec c cat /sys/class/net/veth-c/address)
IDX=$($B cat /sys/class/net/veth-bc/ifindex)
$BT map update name macs key 0 0 0 0 value $(hex $SRC) $(hex $DST)
$BT map update name out key 0 0 0 0 value $IDX 0 0 0
$BT map dump name out
