#!/bin/sh
# check.sh - what frequency control does this machine expose?
ls /sys/devices/system/cpu/cpu0/cpufreq 2>&1
cpupower frequency-info 2>&1 | head -3
grep -m1 -o -w -E "aperfmperf|hwp" /proc/cpuinfo || echo "no aperfmperf or hwp flag in /proc/cpuinfo"
