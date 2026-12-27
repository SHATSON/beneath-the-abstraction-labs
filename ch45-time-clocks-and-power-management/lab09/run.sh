#!/bin/sh
# run.sh - powertop's wake-up report with each kind of waiter running, and the same counted with perf.
P=/usr/lib/linux-tools/6.8.0-155-generic/perf
for mode in none poll1ms poll1ms-slack block; do
  [ $mode != none ] && ./waiter $mode 14 &
  sleep 1
  powertop --time=10 --csv=pt-$mode.csv > /dev/null 2>&1
  echo "== $mode: $(grep -o 'System: *[0-9.]* wakeup/s' pt-$mode.csv)"
  grep -E "^ *[0-9.]+%; *[0-9.]+;" pt-$mode.csv | grep -E "waiter|Timer" | head -3
  wait
done
echo "== perf: high-resolution timers started, per process, 5 s with poll1ms running"
./waiter poll1ms 6 & sleep 0.5
$P record -q -a -e timer:hrtimer_start -o hr.data -- sleep 5 2>/dev/null; wait
$P script -i hr.data -F comm 2>/dev/null | sort | uniq -c | sort -rn | head -5
