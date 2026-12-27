#!/bin/sh
# cg.sh - cgroups v2 by hand: limit memory, process count and CPU for a group of processes,
# watch the kernel enforce each limit, and read the accounting files.
C=/sys/fs/cgroup
echo "### controllers available at the root: $(cat $C/cgroup.controllers)"
echo "+cpu +memory +pids +io" > $C/cgroup.subtree_control      # delegate them to children
mkdir -p $C/lab3
echo "files in a new cgroup: $(ls $C/lab3 | wc -l), e.g. $(ls $C/lab3 | grep -E '^(memory|pids|cpu)\.(max|current|events|stat)$' | tr '\n' ' ')"

echo "### 1. memory: 32 MiB, no swap; a process tries to allocate 100 MiB"
echo 32M > $C/lab3/memory.max; echo 0 > $C/lab3/memory.swap.max
sh -c "echo \$\$ > $C/lab3/cgroup.procs; exec python3 -c '
b = []
for i in range(100):
    b.append(bytearray(1 << 20))          # 1 MiB, touched by the zero fill
    if i % 10 == 9: print(\"allocated\", i + 1, \"MiB\", flush=True)
print(\"done\")'"
echo "exit status: $? (137 = 128 + SIGKILL)"
echo "memory.events: $(tr '\n' ' ' < $C/lab3/memory.events)"
echo "memory.peak: $(cat $C/lab3/memory.peak 2>/dev/null || echo n/a)"
dmesg | grep -E "Memory cgroup out of memory|oom-kill:" | tail -2 | cut -c1-160

echo "### 2. pids: at most 20 tasks; a shell starts sleeps until it can't"
echo max > $C/lab3/memory.max; echo 20 > $C/lab3/pids.max
sh -c "echo \$\$ > $C/lab3/cgroup.procs
  n=0; while [ \$n -lt 50 ]; do sleep 30 & [ \$? -eq 0 ] || break; n=\$((n+1)); done 2>/tmp/fork.err
  echo never reached" &                 # dash gives up when a fork fails, so this never prints
sleep 3
echo "pids.current: $(cat $C/lab3/pids.current)   first error: $(head -1 /tmp/fork.err)"
kill $(cat $C/lab3/cgroup.procs) 2>/dev/null; wait; sleep 1
echo "pids.events: $(cat $C/lab3/pids.events)"

echo "### 3. cpu: 20 ms per 100 ms period (20% of one CPU); a busy loop runs for 5 s of wall time"
echo max > $C/lab3/pids.max; echo "20000 100000" > $C/lab3/cpu.max
before=$(awk '/usage_usec/ {print $2}' $C/lab3/cpu.stat)
sh -c "echo \$\$ > $C/lab3/cgroup.procs; exec timeout 5 sh -c 'while :; do :; done'"
awk -v b=$before '/usage_usec/ {printf "cpu used: %.2f s in 5 s of wall time\n", ($2-b)/1e6} /nr_periods/ {p=$2} /nr_periods|nr_throttled|throttled_usec/ {print $1 ": " $2} /usage_usec/ {u=$2-b} END {printf "usage per elapsed period: %.1f%%\n", 100*u/(p*100000)}' $C/lab3/cpu.stat

echo "### 4. where a process thinks it is: without and with a cgroup namespace"
echo max > $C/lab3/cpu.max
sh -c "echo \$\$ > $C/lab3/cgroup.procs; echo \"  /proc/self/cgroup: \$(cat /proc/self/cgroup)\"
  unshare --cgroup sh -c 'echo \"  in a new cgroup namespace: \$(cat /proc/self/cgroup)\"'"
echo "### cleanup: a cgroup can only be removed once it has no processes"
rmdir $C/lab3 && echo "removed"
