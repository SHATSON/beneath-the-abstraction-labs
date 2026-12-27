#!/bin/bash
# run.sh - two network namespaces joined by a veth pair; Lab 1's server in one, a probing client and the
# toxy.py proxy in the other.  Faults: chunk latency and connection resets from the proxy, packet loss and
# partitions from iptables (this kernel has no netem qdisc).
set -e
unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY
PY=$(cd ..; pwd)/venv/bin/python
cleanup() { for ns in cli srv; do ip netns pids $ns 2>/dev/null | xargs -r kill; ip netns del $ns 2>/dev/null || true; done; }
cleanup; trap cleanup EXIT
ip netns add cli; ip netns add srv
ip link add veth-cli type veth peer name veth-srv
ip link set veth-cli netns cli; ip link set veth-srv netns srv
ip -n cli addr add 10.9.0.1/24 dev veth-cli; ip -n srv addr add 10.9.0.2/24 dev veth-srv
for ns in cli srv; do ip -n $ns link set lo up; done
ip -n cli link set veth-cli up; ip -n srv link set veth-srv up
ip netns exec srv $PY server.py --port 50051 --log > server.log &
ip netns exec cli $PY toxy.py 60000 10.9.0.2:50051 60001 > /dev/null &
sleep 1.5
probe() { ip netns exec cli $PY probe.py "$@"; }
toxic() { echo "$*" | ip netns exec cli $PY -c "import socket,sys; s=socket.create_connection(('127.0.0.1',60001)); s.sendall(sys.stdin.read().encode()); s.recv(10)"; }
loss() { for ns in cli srv; do ip netns exec $ns iptables -F; ip netns exec $ns iptables -A INPUT -m statistic --mode random --probability $1 -j DROP; done; }
flush() { for ns in cli srv; do ip netns exec $ns iptables -F; done; }

echo "### latency and loss (each line: 5 s at ~50 calls/s, deadline 500 ms)"
probe 10.9.0.2:50051 5 "direct, clean veth"
probe 127.0.0.1:60000 5 "through the proxy, no toxics"
toxic latency 20 5;  probe 127.0.0.1:60000 5 "proxy latency 20 +- 5 ms each way"; toxic clear
loss 0.05;           probe 10.9.0.2:50051 5 "direct, 5% packet loss each way"
loss 0.20;           probe 10.9.0.2:50051 5 "direct, 20% packet loss each way"; flush

echo "### a full partition (iptables DROP both ways) from t=3 s to t=6 s"
( sleep 3; ip netns exec srv iptables -A INPUT -s 10.9.0.1 -j DROP; ip netns exec srv iptables -A OUTPUT -d 10.9.0.1 -j DROP
  sleep 3; ip netns exec srv iptables -F ) & job=$!
probe 10.9.0.2:50051 12 "partition 3-6 s" -t
wait $job

echo "### a one-way partition (only replies dropped) from t=2 s to t=4 s"
before=$(grep -c applied server.log || true)
( sleep 2; ip netns exec srv iptables -A OUTPUT -d 10.9.0.1 -j DROP; sleep 2; ip netns exec srv iptables -F ) & job=$!
probe 10.9.0.2:50051 7 "one-way partition 2-4 s" -t > probe.txt
wait $job; cat probe.txt
after=$(grep -c applied server.log)
ok=$(sed -n 's/.*ok *\([0-9]*\), errors.*/\1/p' probe.txt | head -1)
echo "  the server applied $((after - before)) Puts; the client saw $ok succeed"

echo "### the proxy holds all data (timeout toxic) from t=2 s to t=4 s, then resets every connection at t=5 s"
( sleep 2; toxic timeout; sleep 2; toxic clear; sleep 1; toxic reset ) & job=$!
probe 127.0.0.1:60000 7 "timeout 2-4 s, reset at 5 s" -t
wait $job
