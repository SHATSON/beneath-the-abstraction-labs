#!/bin/sh
# use.sh - one pass of the USE checklist (utilisation, saturation, errors) for CPU, memory and disk.
# Samples for about 5 seconds.  Needs sysstat (mpstat, iostat, pidstat) and a kernel with PSI.
echo "== CPU utilisation (mpstat, 5 s average) =="
mpstat -P ALL 5 1 | awk '/Average/ {print $2, "usr="$3, "sys="$5, "iowait="$6, "idle="$NF}'
echo "== CPU saturation: run queue (vmstat r) and PSI =="
vmstat 1 4 | awk 'NR==2 || NR>3 {print $1, $2, $13, $14, $15, $16}'
echo "cpu    $(head -1 /proc/pressure/cpu)"
echo "== Memory utilisation and saturation =="
free -m | awk 'NR<=2'
vmstat 1 2 | awk 'END {print "si="$7, "so="$8}'
echo "memory $(head -1 /proc/pressure/memory)"
echo "== Disk utilisation and saturation (iostat -x, 5 s) =="
iostat -dx vda 5 2 | awk '/^Device/ {h=$0} /^vda/ {l=$0} END {print h; print l}' | \
  awk '{print $1, $2, $8, $12, $22, $23}'
echo "io     $(head -1 /proc/pressure/io)"
echo "io     $(tail -1 /proc/pressure/io)"
echo "== Errors =="
echo "kernel log I/O errors: $(dmesg 2>/dev/null | grep -ciE 'i/o error|blk_update_request')"
echo "== Who: top CPU users, then top writers (pidstat, 5 s each) =="
pidstat -u 5 1 | awk '/^Average/ && $NF != "Command" {print $8, "%CPU", $NF}' | sort -rn | head -4
pidstat -d 5 1 | awk '/^Average/ && $NF != "Command" {print $5, "kB_wr/s", $6, "iodelay", $NF}' | sort -rn | head -3
