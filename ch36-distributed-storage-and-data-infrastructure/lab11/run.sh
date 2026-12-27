#!/bin/sh
# run.sh - the word count twice: with PyFlink's reduce, and with explicit keyed state
export PATH=/home/claude/ch36/venv-flink/bin:$PATH     # the Python workers Flink starts must find pyflink
LOG=/home/claude/ch36/venv-flink/lib/python3.11/site-packages/pyflink/log
for mode in reduce state; do
  echo "### $mode"
  rm -rf /tmp/lab11 $LOG/*.log; mkdir -p /tmp/lab11
  python wordcount.py $mode 2>&1 | grep -E "^job finished|^RuntimeError"
  grep -ohE "Completed checkpoint [0-9]+|Restoring job \S+ from Checkpoint [0-9]+" $LOG/*.log | sed 's/Completed checkpoint/checkpoint/' | awk '/Restoring/{print "  " prev; print "  " $0} {prev=$0} END{print "  last: " prev}'
  python check.py
done
