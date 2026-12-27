#!/bin/sh
# tcapp.sh - two "applications" in two cgroups send traffic over a veth; a tc-BPF program on the
# egress side counts each one's packets and bytes and stamps app "video"'s packets with DSCP 34.
B=/usr/lib/linux-tools/6.8.0-155-generic/bpftool
clang -O2 -g -target bpf -I/usr/include/$(uname -m)-linux-gnu -c tc_app.bpf.c -o tc_app.bpf.o || exit 1
mkdir -p /sys/fs/cgroup && mount -t cgroup2 none /sys/fs/cgroup 2>/dev/null
mkdir -p /sys/fs/cgroup/video /sys/fs/cgroup/backup
ip link set lo up
ip netns add peer; ip link add v0 type veth peer name v1 netns peer
ip addr add 10.7.0.1/24 dev v0; ip link set v0 up
ip -n peer addr add 10.7.0.2/24 dev v1; ip -n peer link set v1 up; ip -n peer link set lo up
tc qdisc add dev v0 clsact
tc filter add dev v0 egress bpf direct-action obj tc_app.bpf.o sec tc
tc filter show dev v0 egress
VID=$(stat -c %i /sys/fs/cgroup/video); BID=$(stat -c %i /sys/fs/cgroup/backup)
echo "cgroup ids: video=$VID backup=$BID"
le64() { python3 -c "import struct,sys; print(' '.join(str(b) for b in struct.pack('<Q', int(sys.argv[1]))))" $1; }
$B map update name dscp key $(le64 $VID) value 34
ip netns exec peer iperf3 -s -p 5201 -D; ip netns exec peer iperf3 -s -p 5202 -D; sleep 1
ip netns exec peer timeout 40 tcpdump -l -ni v1 -v 'tcp and src 10.7.0.1 and tcp[13] & 2 != 0' > /tmp/tos.txt 2>/dev/null &
sleep 12                                             # tcpdump starts slowly on this emulated machine
sh -c 'echo $$ > /sys/fs/cgroup/video/cgroup.procs;  exec iperf3 -c 10.7.0.2 -p 5201 -t 4 -b 50M' > /dev/null &
sh -c 'echo $$ > /sys/fs/cgroup/backup/cgroup.procs; exec iperf3 -c 10.7.0.2 -p 5202 -t 4 -b 10M' > /dev/null &
wait %3 %4 2>/dev/null; sleep 6
echo "### per-application counters (bpftool map dump name traffic):"
$B map dump name traffic -j | python3 -c "
import json,sys
names={$VID:'video',$BID:'backup'}
for e in json.load(sys.stdin):
    k=int.from_bytes(bytes(int(x,16) for x in e['key']),'little'); v=e['value']
    if isinstance(v,dict): p,b=v['packets'],v['bytes']
    else: raw=bytes(int(x,16) for x in v); p=int.from_bytes(raw[:8],'little'); b=int.from_bytes(raw[8:16],'little')
    print(f'  cgroup {k:>6} ({names.get(k,\"other\"):>6}): {p:>7} packets {b:>11} bytes')
"
sleep 2; echo "### SYN packets as received in the peer (tos = DSCP << 2):"; grep -B1 -E "> 10.7.0.2" /tmp/tos.txt | grep -oE "tos 0x[0-9a-f]+|10.7.0.1.[0-9]+ > 10.7.0.2.[0-9]+" | paste - - | head -8
pkill iperf3; ip netns del peer
