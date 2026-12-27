#!/bin/sh
# ovs.sh - three hosts on an Open vSwitch bridge with the userspace (netdev) datapath:
#   client 10.0.0.30 (port 1), web 10.0.0.10 (port 2), db 10.0.0.20 (port 3)
# Usage: sudo ./ovs.sh up | down      (ovsdb-server and ovs-vswitchd must be running)
for ns in client web db; do ip netns del $ns 2>/dev/null; done
ovs-vsctl --if-exists del-br ovsbr
[ "$1" = down ] && exit 0
ovs-vsctl add-br ovsbr -- set bridge ovsbr datapath_type=netdev
n=1
for h in client:30 web:10 db:20; do ns=${h%:*}
  ip netns add $ns; ip -n $ns link set lo up
  ip link add eth0 netns $ns type veth peer name o-$ns
  ip -n $ns addr add 10.0.0.${h#*:}/24 dev eth0; ip -n $ns link set eth0 up
  ip link set o-$ns up
  ovs-vsctl add-port ovsbr o-$ns -- set interface o-$ns ofport_request=$n
  n=$((n + 1))
done
