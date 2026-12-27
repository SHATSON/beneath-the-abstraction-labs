#!/bin/sh
# stress.sh - Lab 12: every collector under the stress harness, then the broken versions
export ASAN_OPTIONS=detect_leaks=0               # reference counting leaks cycles by design
F="-I. -std=c11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -DPOISON"
make -s stress
echo "### the chapter's collectors, 200,000 operations, seeds 1-5"
for c in rc rccycle ms copy gen inc msheap mc; do
    for s in 1 2 3 4 5; do NURSERY_MB=0.02 ./stress-$c 200000 $s > /tmp/stress.out 2>&1 || { echo "$c seed $s FAILED"; head -3 /tmp/stress.out; }; done
    NURSERY_MB=0.02 ./stress-$c 200000 1 2>&1 | tail -1
done
echo "### MMTk plans (Lab 10), 1,000,000 operations, 1 MB heap"
gcc -std=c11 -O1 -g -o stress-mmtk stress.c rt.c ../mmtk/target/release/libtinymmtk.a -lpthread -ldl -lm
for p in SemiSpace MarkSweep Immix GenCopy GenImmix StickyImmix; do MMTK_PLAN=$p HEAP_KB=1024 ./stress-mmtk 1000000 2 2>&1 | tail -1; done
echo "### broken versions"
gcc $F -o stress-rccycle-first first/rccycle-first.c stress.c rt.c
gcc $F -o stress-msheap-first first/msheap-first.c stress.c rt.c
gcc $F -o stress-inc-first first/inc-first.c stress.c rt.c
gcc $F -DNO_BARRIER -o stress-gen-nobarrier gen.c stress.c rt.c
gcc $F -DNO_BARRIER -o stress-inc-nobarrier inc.c stress.c rt.c
gcc $F -DNO_BARRIER -DMARK_STEP=1 -o stress-inc-nobarrier-step1 inc.c stress.c rt.c
for b in rccycle-first msheap-first inc-first gen-nobarrier inc-nobarrier inc-nobarrier-step1; do
    echo "== $b"
    NURSERY_MB=0.02 ./stress-$b 200000 1 2>&1 | grep -E "FAILED|all passed|ERROR: AddressSanitizer|^    #0 |^    #1 " | head -5
done
echo "### the ordinary workload without barriers"
gcc -std=c11 -O2 -DNO_BARRIER -o gen-nobarrier gen.c work.c rt.c && ./gen-nobarrier frag 16 | grep checksum; ./gen-nobarrier trees 8 > /dev/null 2>&1; echo "gen-nobarrier trees 8: exit status $?"
gcc -std=c11 -O2 -DNO_BARRIER -o inc-nobarrier inc.c work.c rt.c && ./inc-nobarrier trees 8 | head -1; ./inc-nobarrier rings 8 | head -1
