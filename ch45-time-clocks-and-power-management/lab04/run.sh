#!/bin/sh
# run.sh - PTP between the namespaces: 90 s on an idle machine, then 90 s with both CPUs busy.
ip netns exec gm ptp4l -f gm.cfg -i veth-gm -m > gm.log 2>&1 & GM=$!
sleep 2
ip netns exec slave timeout 90 ptp4l -f slave.cfg -i veth-sl -m > slave-idle.log 2>&1
timeout 95 sh -c 'while :; do :; done' & timeout 95 sh -c 'while :; do :; done' &
ip netns exec slave timeout 90 ptp4l -f slave.cfg -i veth-sl -m > slave-busy.log 2>&1
sleep 6; kill $GM                      # the spinners end by themselves
