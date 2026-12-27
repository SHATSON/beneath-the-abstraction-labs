#!/bin/sh
# offload.sh - throughput, and the number and size of packets veth-a transmits, for several
# offload settings on the veth pair.
# Usage: sudo ./offload.sh   (after twohosts.sh up)
P=/usr/lib/linux-tools/6.8.0-155-generic
run() {	# $1 = label, $2 = ethtool features for veth-a, $3 = features for veth-b
	ip netns exec a ethtool -K veth-a $2 >/dev/null 2>&1
	ip netns exec b ethtool -K veth-b $3 >/dev/null 2>&1
	ip netns exec b iperf3 -s -1 -D; sleep 0.3
	$P/perf stat -a -x, -e net:net_dev_xmit --filter 'name == "veth-a"' -o /tmp/ps.txt -- \
		ip netns exec a iperf3 -c 10.0.0.2 -t 5 -J > /tmp/ip.json
	python3 - "$1" <<'PY'
import json, sys
r = json.load(open("/tmp/ip.json"))["end"]
xmits = int([l for l in open("/tmp/ps.txt") if "net_dev_xmit" in l][0].split(",")[0])
sent = r["sum_sent"]["bytes"]
print(f"{sys.argv[1]:34s} {r['sum_received']['bits_per_second']/1e9:5.1f} Gbit/s  "
      f"{xmits/1e3:6.0f}k packets from veth-a, {sent/xmits:7.0f} bytes each  "
      f"CPU (sender) {r['cpu_utilization_percent']['host_total']:3.0f}%")
PY
}
run "defaults (TSO, GSO on; GRO off)" "tso on gso on" "gro off"
run "TSO off (GSO still on)" "tso off gso on" "gro off"
run "TSO and GSO off" "tso off gso off" "gro off"
run "TSO, GSO off; GRO on at receiver" "tso off gso off" "gro on"
run "TSO, GSO, TX checksum off" "tso off gso off tx off" "gro off"
ip netns exec a ethtool -K veth-a tso on gso on tx on >/dev/null 2>&1
ip netns exec b ethtool -K veth-b gro off >/dev/null 2>&1
