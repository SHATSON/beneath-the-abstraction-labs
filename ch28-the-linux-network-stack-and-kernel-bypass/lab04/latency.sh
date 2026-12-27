#!/bin/sh
# latency.sh - ping's RTT while a bulk TCP transfer fills the shaped link.
# Usage: sudo ./latency.sh separate|shared LEAF LOAD
#   LOAD: the iperf3 client options for the bulk transfer, e.g. "-C cubic" or "-u -b 200M"
#   separate: ICMP has its own HTB class (as htb.sh sets up); shared: ICMP joins the bulk class
cd "$(dirname "$0")"
./htb.sh "$2" 2>/dev/null
[ "$1" = shared ] && ip netns exec a tc filter del dev veth-a parent 1: prio 1
ip netns exec b iperf3 -s -p 5201 -1 -D; sleep 0.3
ip netns exec a iperf3 -c 10.0.0.2 -p 5201 -t 8 $3 > /dev/null &
sleep 2
ip netns exec a ping -c 20 -i 0.2 -q 10.0.0.2 | tail -1
wait
