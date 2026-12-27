#!/bin/sh
# run.sh - 5000 ticks of each timer: idle machine, 1 ns timer slack, both CPUs busy, busy + SCHED_FIFO.
for mode in timerfd nanosleep; do
  echo "== idle";                        ./timers $mode 5000
  echo "== idle, timer slack 1 ns";      SLACK_NS=1 ./timers $mode 5000
  timeout 12 sh -c 'while :; do :; done' & timeout 12 sh -c 'while :; do :; done' &   # two spinners
  sleep 1
  echo "== both CPUs busy";              ./timers $mode 5000
  echo "== both CPUs busy, SCHED_FIFO";  chrt -f 50 ./timers $mode 5000
  wait
done
