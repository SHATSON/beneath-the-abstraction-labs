#!/bin/sh
# ns.sh - namespaces by hand: what a process sees before and after unshare(1), and how a
# second process joins those namespaces with nsenter(1).
echo "### the host's view"
echo "hostname: $(hostname)   pid of this shell: $$   processes: $(ps -e --no-headers | wc -l)"
echo "namespaces of this shell:"; ls -l /proc/$$/ns | awk 'NR>1 {print "  " $9, $11}'
echo "### inside: new UTS, PID, mount, IPC and network namespaces"
unshare --uts --pid --mount --ipc --net --fork --mount-proc sh -c '
  hostname box1
  echo "hostname: $(hostname)   pid of this shell: $$   processes: $(ps -e --no-headers | wc -l)"
  echo "ps:"; ps -o pid,comm | sed "s/^/  /"
  echo "network interfaces:"; ip -br link | sed "s/^/  /"
  echo "namespaces now:"
  for n in uts pid mnt ipc net cgroup user time; do echo "  $n -> $(readlink /proc/self/ns/$n)"; done
  sleep 6' &
sleep 3
P=$(pgrep -x sleep | head -1)
echo "### from the host: the container's sleep is pid $P here"
echo "its hostname via nsenter: $(nsenter --target $P --uts hostname)"
echo "its processes via nsenter:"; nsenter --target $P --pid --mount ps -o pid,comm | sed "s/^/  /"
echo "lsns for that process:"; lsns -p $P -o NS,TYPE,NPROCS,PID,COMMAND | cut -c1-60 | sed "s/^/  /"
wait
