#!/bin/sh
# net.sh - a small office behind a router:
#   lan1 192.168.1.10, lan2 192.168.1.20  --br-lan--  router (192.168.1.1 | 203.0.113.1)  --  inet 203.0.113.99
# Usage: sudo ./net.sh up | down
set -e
for ns in lan1 lan2 router inet; do ip netns del $ns 2>/dev/null || true; done
[ "$1" = down ] && exit 0
for ns in lan1 lan2 router inet; do ip netns add $ns; ip -n $ns link set lo up; done
ip -n router link add br-lan type bridge; ip -n router link set br-lan up
ip -n router addr add 192.168.1.1/24 dev br-lan
for h in lan1:10 lan2:20; do n=${h%:*}; ip link add eth0 netns $n type veth peer name p-$n netns router
  ip -n $n addr add 192.168.1.${h#*:}/24 dev eth0; ip -n $n link set eth0 up
  ip -n $n route add default via 192.168.1.1
  ip -n router link set p-$n master br-lan up; done
ip link add wan netns router type veth peer name eth0 netns inet
ip -n router addr add 203.0.113.1/24 dev wan; ip -n router link set wan up
ip -n inet addr add 203.0.113.99/24 dev eth0; ip -n inet link set eth0 up
ip netns exec router sysctl -q -w net.ipv4.ip_forward=1
