#!/bin/sh
# run-guest.sh - boot the guest under QEMU's TCG emulator on a q35 machine, which has an HPET and an ACPI PM timer.
qemu-system-x86_64 -machine q35 -cpu max -smp 1 -m 256 -nographic -no-reboot \
    -kernel build/arch/x86/boot/bzImage -initrd initramfs.cpio -append "console=ttyS0 quiet" 2>&1 |
    tr -d '\r' | sed -n '/^tsc: /,$p'
