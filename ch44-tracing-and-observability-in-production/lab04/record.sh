#!/bin/sh
# record.sh - user-space events with LTTng and kernel events with perf, on the same clock
# (CLOCK_MONOTONIC: LTTng's default, and perf's -k mono).
set -e
PERF=/usr/lib/linux-tools/6.8.0-155-generic/perf
rm -rf ust kernel.data
lttng create lab4 --output=$PWD/ust >/dev/null
lttng enable-event --userspace 'app:*' >/dev/null
lttng add-context --userspace --type=vtid >/dev/null
lttng start >/dev/null
$PERF record -q -k mono -o kernel.data -a \
    -e sched:sched_switch -e sched:sched_wakeup \
    -e syscalls:sys_enter_fsync -e syscalls:sys_exit_fsync \
    -e syscalls:sys_enter_clock_nanosleep -e syscalls:sys_exit_clock_nanosleep \
    -e block:block_rq_issue -e block:block_rq_complete \
    -- ./app
lttng stop >/dev/null; lttng destroy >/dev/null
