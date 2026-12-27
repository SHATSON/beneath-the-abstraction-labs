#!/bin/sh
# sweep.sh - Cubic's throughput over an emulated 100 Mbit/s path, for several round-trip times and
# loss rates. Each point: a fresh link (wan.sh), an 8-second iperf3 transfer. Output: CSV.
cd "$(dirname "$0")/.."
echo "rtt_ms,loss_pct,mbit"
for delay in 5 20 50; do
	for loss in 0 0.1 0.3 1 3; do
		./wan.sh down; ./wan.sh up $delay $loss 100 500
		ip netns exec b iperf3 -s -1 -D; sleep 0.3
		mbit=$(ip netns exec a iperf3 -c 10.0.0.2 -t 8 -C cubic -J | python3 -c \
			"import json,sys; print(round(json.load(sys.stdin)['end']['sum_received']['bits_per_second']/1e6,1))")
		echo "$((2 * delay)),$loss,$mbit"
	done
done
./wan.sh down
