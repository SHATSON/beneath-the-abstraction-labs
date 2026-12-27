#!/bin/sh
# record.sh - record scheduling and interrupt tracepoints system-wide while the workload runs.
T=/sys/kernel/tracing
mountpoint -q $T || mount -t tracefs nodev $T
echo 0 > $T/tracing_on; echo > $T/trace
echo 8192 > $T/buffer_size_kb                       # per CPU
echo boot > $T/trace_clock 2>/dev/null || echo mono > $T/trace_clock
for e in sched/sched_switch sched/sched_wakeup sched/sched_waking sched/sched_process_exec \
         sched/sched_process_exit irq/irq_handler_entry irq/softirq_entry; do
    echo 1 > $T/events/$e/enable
done
echo 1 > $T/tracing_on
./workload.sh
echo 0 > $T/tracing_on
cat $T/trace > system.ftrace.txt
echo 0 > $T/events/enable
grep -c . system.ftrace.txt; head -3 $T/per_cpu/cpu0/stats; cat $T/per_cpu/cpu*/stats | grep -E "^(overrun|dropped)"
