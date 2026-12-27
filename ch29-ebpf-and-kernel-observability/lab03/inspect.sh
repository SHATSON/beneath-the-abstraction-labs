#!/bin/sh
# inspect.sh - start a bpftrace program in the background, then look at what it loaded into the
# kernel with bpftool: programs, maps, their contents, the verified and JIT-compiled code, BTF.
B=/usr/lib/linux-tools/6.8.0-155-generic/bpftool
bpftrace -e 'tracepoint:syscalls:sys_enter_openat { @opens[comm] = count(); }' > /dev/null 2>&1 &
BT=$!
sleep 25; for i in 1 2 3; do cat /etc/hostname > /dev/null; done
echo "### bpftool prog list (the programs loaded now)"; $B prog list
ID=$($B prog list | awk -F: '/tracepoint/ {print $1; exit}')
echo "### bpftool prog show id $ID --pretty (JSON)"; $B prog show id $ID --pretty | head -30
echo "### bpftool prog dump xlated id $ID (the bytecode after verification), first 24 lines"; $B prog dump xlated id $ID | head -24
echo "### bpftool prog dump jited id $ID (native x86-64 code), first 16 lines"; $B prog dump jited id $ID | head -16
echo "### bpftool map list"; $B map list
MID=$($B map list | awk -F: '/hash/ {print $1; exit}')
echo "### bpftool map dump id $MID"; $B map dump id $MID | head -30
echo "### bpftool perf list (which process attached what)"; $B perf list
echo "### bpftool feature probe kernel | grep -c 'is available'"; $B feature probe kernel 2>/dev/null | grep -c "is available"
echo "### bpftool btf dump file /sys/kernel/btf/vmlinux format c | wc -l"; $B btf dump file /sys/kernel/btf/vmlinux format c | wc -l
kill $BT
