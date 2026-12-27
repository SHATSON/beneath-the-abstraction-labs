#!/bin/sh
# disk.sh - sequential and small-block I/O on the data disk (/dev/vdb or /dev/sda), bypassing
# the guest's page cache (O_DIRECT), so every request reaches the emulated device.
modprobe ahci 2>/dev/null; modprobe sd_mod 2>/dev/null; sleep 2
D=$(ls /dev/vdb /dev/sda 2>/dev/null | head -1)     # the data disk: virtio-blk or AHCI
echo "device $D: $(cat /sys/block/${D#/dev/}/device/model 2>/dev/null || echo virtio-blk)"
dd if=/dev/zero of=$D bs=1M count=256 oflag=direct 2>&1 | tail -1 | sed 's/^/  write 1 MB blocks: /'
dd if=$D of=/dev/null bs=1M count=256 iflag=direct 2>&1 | tail -1 | sed 's/^/  read  1 MB blocks: /'
dd if=$D of=/dev/null bs=4k count=8192 iflag=direct 2>&1 | tail -1 | sed 's/^/  read  4 KB blocks: /'
