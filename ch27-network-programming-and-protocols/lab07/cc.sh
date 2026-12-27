#!/bin/sh
# cc.sh - compare TCP congestion control algorithms on an emulated link.
# Usage: sudo ./cc.sh DELAY_MS LOSS_PERCENT RATE_MBIT QUEUE_PACKETS
# For each algorithm: a 15-second iperf3 transfer from a to b, with ping measuring the RTT alongside.
cd "$(dirname "$0")/.."
for cc in cubic bbr; do
	./wan.sh down; ./wan.sh up "$1" "$2" "$3" "$4"
	ip netns exec b iperf3 -s -1 -D
	sleep 0.5
	ip netns exec a ping -i 0.2 -c 70 -q 10.0.0.2 > /tmp/ping.txt &
	ip netns exec a iperf3 -c 10.0.0.2 -t 15 -C $cc -J > /tmp/iperf.json
	wait
	python3 - "$cc" <<'PY'
import json, re, sys
r = json.load(open("/tmp/iperf.json"))["end"]
rtt = re.search(r"= ([\d.]+)/([\d.]+)/([\d.]+)", open("/tmp/ping.txt").read()).groups()
print(f"{sys.argv[1]:6s} {r['sum_received']['bits_per_second']/1e6:6.1f} Mbit/s  "
      f"{r['sum_sent']['retransmits']:5d} retransmits  ping RTT min/avg/max {rtt[0]}/{rtt[1]}/{rtt[2]} ms")
PY
done
./wan.sh down
