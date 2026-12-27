#!/bin/sh
# oneliners.sh - classic bpftrace one-liners, each run while a small workload executes.
# Usage: ./oneliners.sh     (run inside the lab guest, as root)
# The workload repeats for 20 s, so it is still running once the probes are attached
# (attaching takes seconds on this emulated machine). Each one-liner stops itself after 5 s.
work() { end=$(($(date +%s) + 20)); while [ $(date +%s) -lt $end ]; do
  ls /usr/bin > /dev/null; cat /etc/os-release > /dev/null; ls /nonexistent 2>/dev/null
  dd if=/dev/zero of=/tmp/f bs=4k count=500 2>/dev/null; sleep 0.5; done; }
run() { echo "### $1"; shift; work & W=$!; timeout 40 bpftrace -e "$@" 2>&1 | grep -v "^Attaching"; kill $W 2>/dev/null; wait $W 2>/dev/null; echo; }

run "1. system calls by process" \
  'tracepoint:raw_syscalls:sys_enter { @[comm] = count(); } interval:s:5 { exit(); }'
run "2. files opened, with the opener" \
  'tracepoint:syscalls:sys_enter_openat /comm != "bpftrace"/ { printf("%-6d %-8s %s\n", pid, comm, str(args->filename)); } interval:s:5 { exit(); }'
run "3. read() latency histogram, microseconds" \
  'tracepoint:syscalls:sys_enter_read { @s[tid] = nsecs; }
   tracepoint:syscalls:sys_exit_read /@s[tid]/ { @us = hist((nsecs - @s[tid]) / 1000); delete(@s[tid]); }
   interval:s:5 { exit(); }'
run "4. bytes written per process (vfs_write kprobe, return value)" \
  'kretprobe:vfs_write /retval > 0/ { @bytes[comm] = sum(retval); } interval:s:5 { exit(); }'
run "5. which syscalls failed, and with which errno" \
  'tracepoint:raw_syscalls:sys_exit /args->ret < 0/ { @[comm, args->id, - args->ret] = count(); } interval:s:5 { exit(); }'
