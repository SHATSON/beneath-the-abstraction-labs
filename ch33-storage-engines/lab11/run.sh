#!/bin/sh
# run.sh - mmap vs pread vs an O_DIRECT buffer pool on a 2 GiB file, in a 256 MiB memory cgroup
gcc -O2 -Wall -o access access.c -lm || exit 1
CG=/sys/fs/cgroup/memory/lab11
mkdir -p $CG && echo $((256 * 1024 * 1024)) > $CG/memory.limit_in_bytes
[ -f data.bin ] || fio --name=mk --filename=data.bin --size=2G --rw=write --bs=1M --direct=1 > /dev/null
echo "### the device: 4 KiB random reads with O_DIRECT (fio, 8 s)"
fio --name=rr --filename=data.bin --rw=randread --bs=4k --direct=1 --ioengine=psync --runtime=8 --time_based | grep -E "IOPS|clat \(usec\)"
for pat in uniform zipf scan; do
  for mode in mmap mmapR pread pool; do
    sync; echo 3 > /proc/sys/vm/drop_caches; echo 0 > $CG/memory.failcnt 2>/dev/null
    sh -c "echo \$\$ > $CG/tasks; exec ./access $mode $pat 400000"
  done
done
echo "cgroup peak usage: $(($(cat $CG/memory.max_usage_in_bytes) / 1048576)) MiB of $(($(cat $CG/memory.limit_in_bytes) / 1048576)) MiB"
