#!/bin/sh
# lbnet.sh - a load balancer b in front of two backends, each on its own link:
#   client a 10.0.0.1 --veth-a/veth-b-- b (10.0.0.2, VIP 10.0.0.100)
#   b veth-s1 10.0.11.1 -- s1 10.0.11.2        b veth-s2 10.0.12.1 -- s2 10.0.12.2
# Run after ../twohosts.sh up.  Usage: sudo ./lbnet.sh up | down
for ns in s1 s2; do ip netns del $ns 2>/dev/null; done
ip -n b addr del 10.0.0.100/32 dev lo 2>/dev/null
[ "$1" = down ] && exit 0
ip -n b addr add 10.0.0.100/32 dev lo           # so that b answers ARP for the VIP
ip netns exec b sysctl -q -w net.ipv4.ip_forward=1
for i in 1 2; do
  ip netns add s$i; ip -n s$i link set lo up
  ip link add veth-s$i netns b type veth peer name eth0 netns s$i
  ip -n b addr add 10.0.1$i.1/24 dev veth-s$i; ip -n b link set veth-s$i up
  ip -n s$i addr add 10.0.1$i.2/24 dev eth0; ip -n s$i link set eth0 up
  ip -n s$i route add default via 10.0.1$i.1
  # each backend serves a page that names it
  ip netns exec s$i sh -c "mkdir -p /tmp/www-s$i && echo 'served by s$i' > /tmp/www-s$i/index.html && \
    cd /tmp/www-s$i && setsid python3 -m http.server 80 >/dev/null 2>&1 &"
done
