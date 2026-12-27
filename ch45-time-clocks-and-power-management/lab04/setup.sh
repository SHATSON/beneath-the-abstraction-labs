#!/bin/sh
# setup.sh - two network namespaces joined by a veth pair: "gm" (grandmaster) and "slave".
ip netns add gm; ip netns add slave
ip link add veth-gm type veth peer name veth-sl
ip link set veth-gm netns gm; ip link set veth-sl netns slave
ip -n gm addr add 10.45.0.1/24 dev veth-gm; ip -n slave addr add 10.45.0.2/24 dev veth-sl
ip -n gm link set veth-gm up; ip -n slave link set veth-sl up
ip -n gm link set lo up; ip -n slave link set lo up
ip netns exec slave ethtool -T veth-sl
