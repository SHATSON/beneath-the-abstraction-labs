#!/bin/sh
# boot.sh - boot the Chapter 29 lab guest: the Ubuntu 24.04 guest of Chapter 30, run by QEMU's
# software emulator (TCG), with the BPF LSM enabled on the kernel command line. The host
# directory ./share appears in the guest as /lab; the guest runs /lab/run.sh and powers off.
# Usage: ./boot.sh [MEM_MB] [extra qemu args...]
cd "$(dirname "$0")"
MEM=${1:-3072}; [ $# -gt 0 ] && shift
exec qemu-system-x86_64 -machine q35,accel=tcg -cpu EPYC -smp 2 -m $MEM \
  -kernel vmlinuz -append "console=ttyS0 root=/dev/vda rw init=/sbin/labinit quiet lsm=lockdown,capability,landlock,yama,bpf" \
  -drive file=guest/rootfs.img,format=raw,if=virtio \
  -virtfs local,path=share,mount_tag=lab,security_model=none \
  -nographic -no-reboot "$@" 2>/dev/null
