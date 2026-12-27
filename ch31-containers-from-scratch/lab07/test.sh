#!/bin/sh
# test.sh - build the sandbox, look at the filter, then run operations inside it.
gcc -O2 -Wall -o sandbox sandbox.c -lseccomp || exit 1
echo "### the filter in libseccomp's pseudo-code (first lines)"; ./sandbox --dump | head -24
echo "### inside the sandbox"
./sandbox sh -c '
  echo "  Seccomp field: $(grep -E "^(Seccomp|Seccomp_filters|NoNewPrivs)" /proc/self/status | tr "\t\n" "  ")"
  mount -t tmpfs t /mnt 2>&1 | sed "s/^/  mount: /"
  unshare -U true 2>&1 | sed "s/^/  unshare: /"
  mkdir -m 0755 /tmp/a && echo "  mkdir 0755: ok"
  mkdir -m 0777 /tmp/b 2>&1 | sed "s/^/  mkdir 0777: /"
  strace -f true 2>&1 | head -1 | sed "s/^/  strace: /"
  echo "  now calling reboot(2)..."; python3 -c "import ctypes; ctypes.CDLL(None).reboot(0x4321fedc)"
  echo "  python3 exit status: $?  (159 = 128 + 31, SIGSYS)"'
echo "### the kernel log records the kill"; dmesg | grep -E "type=1326|syscall=169" | tail -1 | cut -c1-220
echo "### mount outside the sandbox still works:"; mount -t tmpfs t /mnt && echo "  ok" && umount /mnt
