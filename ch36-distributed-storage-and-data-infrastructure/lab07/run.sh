#!/bin/sh
# run.sh - each experiment on a fresh three-server JetStream cluster; the restart experiment four times
for mode in speed failover restart restart restart restart; do
  echo "### $mode"
  ./cluster.sh stop; SYNC=2m ./cluster.sh start > /dev/null
  ../venv/bin/python bench.py $mode
done
./cluster.sh stop
