#!/bin/sh
# timens.sh - a time namespace shifts CLOCK_MONOTONIC and CLOCK_BOOTTIME for the processes inside it,
# which is how a container can be migrated to another machine without its clocks jumping backwards.
echo "host:           uptime $(cut -d' ' -f1 /proc/uptime) s"
unshare --time --boottime 86400 --monotonic 3600 sh -c 'echo "in namespace:   uptime $(cut -d" " -f1 /proc/uptime) s"; cat /proc/self/timens_offsets'
echo "host again:     uptime $(cut -d' ' -f1 /proc/uptime) s"
