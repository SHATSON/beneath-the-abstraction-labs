#!/bin/sh
# run.sh - Lab 8: GcBench under five OpenJDK collectors, 1 GB heap; GC logs in logs/
mkdir -p logs
for gc in G1 Z Shenandoah Parallel Serial; do
    flags="-XX:+Use${gc}GC"; [ $gc = Z ] && flags="$flags -XX:+ZGenerational"
    /usr/bin/time -f "  wall %e s, user %U s, sys %S s, max RSS %M KB" \
        java -Xmx1g $flags -Xlog:gc,safepoint:file=logs/$gc.log GcBench 2>&1 | grep -v '^Picked up' | sed "s/^/$gc: /"
done
