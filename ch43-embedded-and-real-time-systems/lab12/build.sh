#!/bin/sh
# build.sh - bootloader, v1 for slot A, v2 for slot B, each wrapped with its header.
set -e
F="-mcpu=cortex-m3 -mthumb -Os -g -ffreestanding -nostdlib -Wall"
arm-none-eabi-gcc $F -T boot.ld boot.c -o boot.elf
build() {  # build VERSION SLOTNAME SLOTADDR
    sed "s/SLOT/$3/" app.ld.in > app_$2.ld
    arm-none-eabi-gcc $F -DVERSION=$1 -DAPP_SLOT=$3 -T app_$2.ld app.c -o app_v$1.elf
    arm-none-eabi-objcopy -O binary app_v$1.elf app_v$1.bin
    python3 mkimage.py app_v$1.bin app_v$1.img $1
}
build 1 A 0x00004000
build 2 B 0x00040000
arm-none-eabi-size boot.elf app_v1.elf app_v2.elf
