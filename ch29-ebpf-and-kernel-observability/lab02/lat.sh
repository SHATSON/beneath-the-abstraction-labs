#!/bin/sh
# lat.sh - latency histograms with eBPF: block I/O (issue to completion) and TCP round-trip time.
# Usage: ./lat.sh      (run inside the lab guest, as root)
truncate -s 256M /tmp/disk.img; L=$(losetup -f --show /tmp/disk.img)
echo "### 1. block I/O latency by operation (bpftrace), workload: O_DIRECT 4 KB reads and 1 MB writes on $L and vda"
(sleep 8; dd if=/dev/zero of=$L bs=1M count=64 oflag=direct 2>/dev/null; dd if=/dev/vda of=/dev/null bs=4k count=3000 iflag=direct 2>/dev/null) &
timeout 60 bpftrace -e '
tracepoint:block:block_rq_issue { @start[args->dev, args->sector] = nsecs; }
tracepoint:block:block_rq_complete /@start[args->dev, args->sector]/ {
  @usecs[args->rwbs, args->dev >> 20, args->dev & 0xfffff] = hist((nsecs - @start[args->dev, args->sector]) / 1000);
  delete(@start[args->dev, args->sector]);
}
interval:s:25 { clear(@start); exit(); }' 2>&1 | grep -v Attaching
wait
echo "### 2. the same with BCC's biolatency, per disk"
(sleep 8; dd if=/dev/vda of=/dev/null bs=4k count=3000 iflag=direct skip=5000 2>/dev/null) &
timeout 60 biolatency-bpfcc -D 20 1 2>&1
wait
losetup -d $L
echo "### 3. TCP smoothed RTT histogram over a veth link with netem delay 5 ms +- 2 ms"
ip netns add peer; ip link add v0 type veth peer name v1 netns peer
ip addr add 10.7.0.1/24 dev v0; ip link set v0 up
ip -n peer addr add 10.7.0.2/24 dev v1; ip -n peer link set v1 up; ip -n peer link set lo up
tc qdisc add dev v0 root netem delay 5ms 2ms
ip netns exec peer iperf3 -s -D; sleep 1
(sleep 8; iperf3 -c 10.7.0.2 -t 6 -b 20M > /dev/null) &
timeout 60 bpftrace -e '
kprobe:tcp_rcv_established {
  $tp = (struct tcp_sock *)arg0;
  @srtt_us[comm] = hist(($tp->srtt_us >> 3));
}
interval:s:20 { exit(); }' 2>&1 | grep -v Attaching
wait; pkill iperf3; ip netns del peer
