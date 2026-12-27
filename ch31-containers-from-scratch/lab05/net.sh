#!/bin/sh
# net.sh - container networking by hand, the way Docker's default "bridge" network works:
# a Linux bridge on the host, one veth pair per container, NAT for outbound traffic, and
# DNAT for a published port. A third namespace, "wan", plays the outside world.
set -e
ip link add br0 type bridge; ip addr add 10.31.0.1/24 dev br0; ip link set br0 up
for i in 2 3; do
  ip netns add c$i
  ip link add veth-c$i type veth peer name eth0 netns c$i     # one end on the host...
  ip link set veth-c$i master br0 up                         # ...plugged into the bridge
  ip -n c$i addr add 10.31.0.$i/24 dev eth0                  # the other end is the container's eth0
  ip -n c$i link set eth0 up; ip -n c$i link set lo up
  ip -n c$i route add default via 10.31.0.1
done
ip netns add wan                                             # the "internet"
ip link add uplink type veth peer name eth0 netns wan
ip addr add 198.51.100.1/24 dev uplink; ip link set uplink up
ip -n wan addr add 198.51.100.2/24 dev eth0; ip -n wan link set eth0 up; ip -n wan link set lo up
set +e
echo "### the host's view"; ip -br addr | grep -E "br0|veth|uplink" | sed 's/^/  /'; bridge link | sed 's/^/  /'
echo "### c2 -> c3 across the bridge"; ip netns exec c2 busybox ping -c2 -W2 10.31.0.3 | grep -E "bytes from|loss"
echo "### c2 -> wan before NAT and forwarding"; ip netns exec c2 busybox ping -c1 -W2 198.51.100.2 | grep -E "loss"
sysctl -qw net.ipv4.ip_forward=1
iptables -t nat -A POSTROUTING -s 10.31.0.0/24 ! -o br0 -j MASQUERADE
echo "### c2 -> wan with forwarding and MASQUERADE; tcpdump in wan shows who it thinks is talking"
ip netns exec wan timeout 25 tcpdump -l -ni eth0 icmp 2>/dev/null > /tmp/wan.txt &
sleep 12
ip netns exec c2 busybox ping -c2 -W2 198.51.100.2 | grep -E "bytes from|loss"
sleep 2; head -2 /tmp/wan.txt | cut -c17-100
echo "### publish c2's port 80 on the host's port 8080 (DNAT)"
mkdir -p /tmp/www && echo "hello from container c2" > /tmp/www/index.html
ip netns exec c2 busybox httpd -p 80 -h /tmp/www
iptables -t nat -A PREROUTING -p tcp --dport 8080 -j DNAT --to-destination 10.31.0.2:80
ip netns exec wan curl -s --max-time 5 http://198.51.100.1:8080/ | sed 's/^/  wan got: /'
echo "### the NAT rules and their packet counters"; iptables -t nat -L -n -v | grep -E "Chain|MASQ|DNAT" | sed 's/^/  /'
