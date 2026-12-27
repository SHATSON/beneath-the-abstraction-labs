#!/bin/sh
# run.sh - Lab 9: the Go cache workload under different GOGC and GOMEMLIMIT settings
for cfg in "GOGC=25" "GOGC=50" "GOGC=100" "GOGC=200" "GOGC=400" "GOGC=off GOMEMLIMIT=400MiB" "GOGC=100 GOMEMLIMIT=250MiB"; do
    echo "$cfg"
    env $cfg /usr/bin/time -f "  wall %e s, user %U s, max RSS %M KB" ./gcbench 2>&1 | sed 's/^checksum/  checksum/'
done
