#!/bin/sh
# overlay.sh - two "hosts" (h1, h2) on an underlay 172.16.0.0/24, each running two "containers"
# attached to a local bridge. A VXLAN tunnel (VNI 100) joins the two bridges into one L2 segment:
#   c1 10.10.0.1, c2 10.10.0.2 on h1;  c3 10.10.0.3, c4 10.10.0.4 on h2.
# Usage: sudo ./overlay.sh up [CMTU] | down      CMTU = the containers' MTU (default 1500)
set -e
for ns in h1 h2 c1 c2 c3 c4; do ip netns del $ns 2>/dev/null || true; done
[ "$1" = down ] && exit 0
CMTU=${2:-1500}
for ns in h1 h2 c1 c2 c3 c4; do ip netns add $ns; ip -n $ns link set lo up; done
ip link add u0 netns h1 type veth peer name u0 netns h2            # the underlay "cable"
ip -n h1 addr add 172.16.0.1/24 dev u0; ip -n h2 addr add 172.16.0.2/24 dev u0
for h in 1 2; do
  ip -n h$h link set u0 up
  ip -n h$h link add br0 type bridge; ip -n h$h link set br0 up
  peer=172.16.0.$((3 - h))
  ip -n h$h link add vx100 type vxlan id 100 dev u0 local 172.16.0.$h remote $peer dstport 4789
  ip -n h$h link set vx100 master br0 up
done
for c in 1 2 3 4; do h=$(( (c + 1) / 2 ))
  ip link add eth0 netns c$c mtu $CMTU type veth peer name v-c$c netns h$h mtu $CMTU
  ip -n c$c addr add 10.10.0.$c/24 dev eth0; ip -n c$c link set eth0 up
  ip -n h$h link set v-c$c master br0 up
done
