#!/bin/sh
# lb-load.sh - load xdp_lb.o, fill its maps for the lbnet.sh topology, and attach it in b
# (generic mode: Lab 9 showed it is the faster choice on veth).   Usage: sudo ./lb-load.sh up | down
BT=/usr/lib/linux-tools/6.8.0-155-generic/bpftool
B="ip netns exec b"
for d in veth-b veth-s1 veth-s2; do $B ip link set dev $d xdpgeneric off 2>/dev/null; done
rm -rf /run/bpf/lb
[ "$1" = down ] && exit 0
mkdir -p /run/bpf; mountpoint -q /run/bpf || mount -t bpf bpf /run/bpf   # outside /sys: visible in netns
$BT prog loadall xdp_lb.o /run/bpf/lb pinmaps /run/bpf/lb/maps || exit 1
M=/run/bpf/lb/maps
mac() { ip netns exec $1 cat /sys/class/net/$2/address | sed 's/:/ /g; s/\([0-9a-f][0-9a-f]\)/0x\1/g'; }
ip4() { echo "$1" | tr . ' '; }                       # bytes in network order
u32() { printf '%d %d %d %d' $(($1 & 255)) $(($1 >> 8 & 255)) $(($1 >> 16 & 255)) $(($1 >> 24)); }
# ports devmap (updated inside b, because ifindexes belong to a namespace): 0 = veth-b, 1..2 = backends
for i in 0 1 2; do
  dev=veth-b; [ $i -gt 0 ] && dev=veth-s$i
  $B $BT map update pinned $M/ports key $(u32 $i) value $(u32 $($B cat /sys/class/net/$dev/ifindex))
done
# backends: ip, backend MAC, our MAC on that link, devmap slot
for i in 1 2; do
  $BT map update pinned $M/backends key $(u32 $((i - 1))) value \
    $(ip4 10.0.1$i.2) $(mac s$i eth0) $(mac b veth-s$i) $(u32 $i)
done
# config: VIP, number of backends, client-side MAC, our client-side MAC, devmap slot of veth-b
$BT map update pinned $M/cfg key 0 0 0 0 value $(ip4 10.0.0.100) $(u32 2) $(mac a veth-a) $(mac b veth-b) $(u32 0)
$B $BT net attach xdpgeneric pinned /run/bpf/lb/lb_in dev veth-b
for i in 1 2; do $B $BT net attach xdpgeneric pinned /run/bpf/lb/lb_out dev veth-s$i; done
$B $BT net show | head -6
