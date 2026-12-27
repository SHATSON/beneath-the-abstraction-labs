#!/bin/sh
# run.sh - boot the image and type shell commands into its console, a line every second.
( sleep 1; printf 'blink\r'; sleep 1; printf 'blink 100\r'; sleep 1; printf 'blink\r'
  sleep 1; printf 'device list\r'; sleep 1; printf 'kernel thread list\r'; sleep 1 ) |
timeout 8 qemu-system-arm -M lm3s6965evb -kernel build/zephyr/zephyr.elf -nographic -monitor none \
    -serial stdio -trace pl061_set_output -D gpio.log 2>/dev/null | tr -d '\033' | sed 's/\[[0-9;]*m//g; s/\[[0-9]*[DJK]//g'
