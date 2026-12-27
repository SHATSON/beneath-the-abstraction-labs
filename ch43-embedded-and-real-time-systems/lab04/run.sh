#!/bin/sh
# run.sh - boot the sensor console with a TMP105 on the I2C bus; drive the UART from stdin
# and change the sensor's temperature through the QEMU monitor between readings.
rm -f mon.sock
mon() { echo "$1" | socat - UNIX-CONNECT:mon.sock >/dev/null; }
( sleep 1; printf t
  sleep 1; mon "qom-set sensor temperature 31250"; printf t
  sleep 1; mon "qom-set sensor temperature 104000"; printf t
  sleep 1; mon "screendump oled.ppm"; sleep 1 ) |
timeout 7 qemu-system-arm -M lm3s6965evb -kernel sensor.elf -display none \
    -device tmp105,bus=i2c,address=0x48,id=sensor \
    -monitor unix:mon.sock,server,nowait -serial stdio 2>/dev/null
