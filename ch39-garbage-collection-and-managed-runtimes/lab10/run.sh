#!/bin/sh
# run.sh - Lab 10: the chapter's workloads on six MMTk plans, one GC thread, 64 MB heap (frag: 32 MB)
cargo build --release -q
gcc -std=c11 -O2 -o work-mmtk ../rt/work.c ../rt/rt.c target/release/libtinymmtk.a -lpthread -ldl -lm
for w in "trees 64" "frag 32"; do
    echo "### $w"
    for p in SemiSpace MarkSweep Immix GenCopy GenImmix StickyImmix; do
        MMTK_PLAN=$p ./work-mmtk $w | grep -v '^frag: now' | paste -sd' ' | sed 's/; MMTk plan.*//; s/heap held at end.*//'
    done
done
