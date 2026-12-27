#!/bin/sh
# l2dev.sh - run in L1: boot the Lab 3 L2 guest under KVM with emulated or virtio devices, and
# count its VM exits by reason with a tracefs histogram on the kvm_exit tracepoint.
# Usage: ./l2dev.sh emulated|virtio none|disk|net
mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null
T=/sys/kernel/tracing/events/kvm/kvm_exit
if [ "$1" = virtio ]; then
  DEV="-drive file=data.img,format=raw,if=virtio,cache=none -nic user,model=virtio-net-pci"
else
  DEV="-drive file=data.img,format=raw,if=none,id=d,cache=none -device ahci,id=a -device ide-hd,drive=d,bus=a.0 -nic user,model=e1000"
fi
busybox nc -l -p 5001 > /dev/null &                     # the receiver for the guest's 50 MiB
NC=$!
echo 'hist:keys=exit_reason:sort=hitcount.descending' > $T/trigger
qemu-system-x86_64 -accel kvm -cpu max -m 256 -kernel ../vmlinuz -initrd initrd.gz \
  -append "console=ttyS0 reboot=t panic=-1 quiet lpj=4600000 lab3=$2" $DEV \
  -nographic -no-reboot -nodefaults -serial stdio 2>&1 | tr -d '\r' | grep -E "disk|NIC|write|read|sent|nc:"
grep -E "exit_reason" $T/hist | head -8 | awk '{printf "  exit %4d: %8d\n", $3, $6}'
grep Hits $T/hist | sed 's/^/  /'
echo '!hist:keys=exit_reason:sort=hitcount.descending' > $T/trigger
kill $NC 2>/dev/null
