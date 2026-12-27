#!/bin/bash
# run.sh: boot the debug kernel with a second serial port on TCP 4444, break into KGDB, attach gdb
cd /home/claude/ch19/linux
timeout 600 vng --disable-kvm --cpus 2 --qemu-opts '-serial tcp:127.0.0.1:4444,server=on,wait=off' -e '
  cd /home/claude/ch19/lab07; insmod buggy.ko
  sleep 1; echo "KSYMS $(grep -E " (reg|name_length.constprop.0)\s+\[buggy\]" /proc/kallsyms | tr "\n\t" "  ")"
  echo ttyS1 > /sys/module/kgdboc/parameters/kgdboc
  echo "guest: entering kgdb"; echo g > /proc/sysrq-trigger
  echo "guest: resumed"
  sh -c "echo 3 > /proc/buggy"; echo "guest: write returned, sh status $?"
  dmesg | grep -E "device 3|Oops" | tail -3' > /tmp/guest.out 2>&1 &
VNG=$!
for i in $(seq 1 120); do grep -q "entering kgdb" /tmp/guest.out && break; sleep 1; done
sleep 3
# the guest printed where the module's symbols are, from /proc/kallsyms
K=$(grep -o 'KSYMS .*' /tmp/guest.out)
FN=$(echo "$K" | grep -o '[0-9a-f]* t name_length.constprop.0' | cut -d' ' -f1)
REG=$(echo "$K" | grep -o '[0-9a-f]* [dDbBrR] reg ' | cut -d' ' -f1)
echo "name_length at 0x$FN, reg at 0x$REG"
sed "s/@FN@/0x$FN/; s/@REG@/0x$REG/g" /home/claude/ch19/lab08/session.gdb > /tmp/session.gdb
timeout 120 gdb -q -batch -x /tmp/session.gdb vmlinux 2>&1 | grep -vE '^\[|^warning: Section .debug_names|could not convert'
wait $VNG
echo "== guest output"; grep -v KSYMS /tmp/guest.out
