#!/bin/sh
# orphans.sh - the workload: a "server" whose helper processes double-fork and are orphaned.
# Each orphan is re-parented to PID 1 of the namespace, which must reap it when it exits.
trap 'echo "orphans.sh: got SIGTERM, shutting down"; exit 0' TERM
i=0
while [ $i -lt 5 ]; do (sleep 0.2 &) ; i=$((i+1)); done     # five short-lived orphans
while :; do sleep 1; done
