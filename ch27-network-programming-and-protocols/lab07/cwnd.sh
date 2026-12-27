#!/bin/sh
# cwnd.sh - sample the sender's congestion window and RTT estimate with ss every 100 ms.
# Usage: sudo ./cwnd.sh CC DELAY_MS LOSS_PERCENT RATE_MBIT QUEUE_PACKETS > samples.txt
cd "$(dirname "$0")/.."
./wan.sh down; ./wan.sh up "$2" "$3" "$4" "$5"
ip netns exec b iperf3 -s -1 -D
sleep 0.5
ip netns exec a iperf3 -c 10.0.0.2 -t 10 -C "$1" > /dev/null &
start=$(date +%s.%N)
for i in $(seq 1 100); do
	sleep 0.1
	t=$(echo "$(date +%s.%N) - $start" | bc)
	ip netns exec a ss -tin dst 10.0.0.2:5201 | grep -o 'cwnd:[0-9]*\| rtt:[0-9.]*' | tr '\n' ' ' | sed "s/^/$t /"
	echo
done
wait
./wan.sh down
