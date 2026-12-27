#!/bin/sh
# htb.sh - shape veth-a's egress to 100 Mbit/s with HTB: a "bulk" class guaranteed 80 Mbit/s and an
# "interactive" class guaranteed 20 Mbit/s, each allowed to borrow up to 100. ICMP and TCP port 5202
# go to the interactive class, everything else to bulk.
# Usage: sudo ./htb.sh [LEAF]     LEAF = the leaf qdisc for both classes (default pfifo limit 1000)
LEAF=${1:-pfifo limit 1000}
D="ip netns exec a tc"
$D qdisc del dev veth-a root 2>/dev/null
$D qdisc add dev veth-a root handle 1: htb default 20 r2q 200
$D class add dev veth-a parent 1: classid 1:1 htb rate 100mbit ceil 100mbit
$D class add dev veth-a parent 1:1 classid 1:10 htb rate 20mbit ceil 100mbit prio 0
$D class add dev veth-a parent 1:1 classid 1:20 htb rate 80mbit ceil 100mbit prio 1
$D qdisc add dev veth-a parent 1:10 handle 10: $LEAF
$D qdisc add dev veth-a parent 1:20 handle 20: $LEAF
$D filter add dev veth-a parent 1: protocol ip prio 1 u32 match ip protocol 1 0xff flowid 1:10
$D filter add dev veth-a parent 1: protocol ip prio 2 u32 match ip dport 5202 0xffff flowid 1:10
