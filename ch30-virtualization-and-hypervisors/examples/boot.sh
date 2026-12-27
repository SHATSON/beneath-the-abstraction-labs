#!/bin/sh
# boot.sh - boot the lab guest under QEMU's software emulator (TCG), with an emulated AMD CPU
# that has SVM, so the guest kernel can run KVM. The host directory ./share appears in the guest
# as /lab; the guest runs /lab/run.sh and powers off. Serial console output goes to stdout.
# Usage: ./boot.sh [MEM_MB] [extra qemu args...]
cd "$(dirname "$0")"
MEM=${1:-2048}; [ $# -gt 0 ] && shift
exec qemu-system-x86_64 -machine q35,accel=tcg -cpu EPYC,+svm -smp 2 -m $MEM \
  -kernel vmlinuz -append "console=ttyS0 root=/dev/vda rw init=/sbin/labinit quiet" \
  -drive file=guest/rootfs.img,format=raw,if=virtio \
  -virtfs local,path=share,mount_tag=lab,security_model=none \
  -nographic -no-reboot "$@"
