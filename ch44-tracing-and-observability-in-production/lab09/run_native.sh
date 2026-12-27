#!/bin/sh
# run_native.sh - tracepoint cost disabled vs. recording, and system-call cost under a system-wide perf trace.
P=/usr/lib/linux-tools/6.8.0-155-generic/perf
echo "== no session (tracepoint disabled)"; ./bench_ust
echo "== LTTng session recording app:request_start"
lttng create b --output=/tmp/b_trace >/dev/null; lttng enable-event -u app:request_start >/dev/null
lttng start >/dev/null; ./bench_ust; lttng stop >/dev/null
lttng list b | grep "Discarded events" | sort | uniq -c; lttng destroy >/dev/null
echo "trace size: $(du -sh /tmp/b_trace | cut -f1)   events: $(babeltrace2 /tmp/b_trace | wc -l)"
echo "== perf recording raw_syscalls system-wide"
$P record -q -a -e raw_syscalls:sys_enter -e raw_syscalls:sys_exit -o /tmp/sys.data -- ./bench_ust
echo "perf.data size: $(du -sh /tmp/sys.data | cut -f1)"
rm -rf /tmp/b_trace /tmp/sys.data
