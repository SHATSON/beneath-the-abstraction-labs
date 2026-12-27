#!/bin/sh
# compare.sh - boot the same kernel and initramfs three ways under KVM in L1, and time each from
# process start to exit and sample its peak RSS: Firecracker, QEMU -M microvm, QEMU -M q35.
cd "$(dirname "$0")"
now() { cut -d' ' -f1 /proc/uptime; }
ARGS="console=ttyS0 reboot=k panic=1 pci=off quiet lpj=4600000"
run() {   # run NAME COMMAND...: time it, sample its RSS, show the guest's report
  name=$1; shift
  s=$(now)
  "$@" > out.$name 2>&1 &
  P=$!; peak=0
  while kill -0 $P 2>/dev/null; do
    r=$(awk '/VmRSS/{print $2}' /proc/$P/status 2>/dev/null)
    [ -n "$r" ] && [ "$r" -gt "$peak" ] && peak=$r
    sleep 0.2
  done
  e=$(now)
  printf "%-13s %6.2f s to exit, peak RSS %6d kB | %s\n" $name $(awk "BEGIN{print $e - $s}") $peak \
    "$(grep -a 'init: up' out.$name | tr -d '\r' | sed 's/init: //')"
}
rm -f fc.log; touch fc.log
for i in 1 2; do
  run firecracker ./firecracker --no-api --config-file vm.json --log-path fc.log
  run qemu-microvm qemu-system-x86_64 -M microvm -accel kvm -cpu host -m 128 -kernel vmlinux -initrd initrd.gz \
      -append "$ARGS" -nodefaults -no-user-config -nographic -serial stdio -no-reboot
  run qemu-q35 qemu-system-x86_64 -M q35 -accel kvm -cpu host -m 128 -kernel vmlinux -initrd initrd.gz \
      -append "$ARGS" -nodefaults -no-user-config -nographic -serial stdio -no-reboot
done
