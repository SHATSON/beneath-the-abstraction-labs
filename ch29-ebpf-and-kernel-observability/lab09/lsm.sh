#!/bin/sh
# lsm.sh - build and attach the BPF LSM program, then try to run programs from /tmp and /usr/bin.
B=/usr/lib/linux-tools/6.8.0-155-generic/bpftool
echo "active LSMs: $(cat /sys/kernel/security/lsm)"
cp ../lab04/vmlinux.h . 2>/dev/null || $B btf dump file /sys/kernel/btf/vmlinux format c > vmlinux.h
clang -O2 -g -target bpf -D__TARGET_ARCH_x86 -c noexec_tmp.bpf.c -o noexec_tmp.bpf.o || exit 1
cp /usr/bin/true /tmp/true; printf '#!/bin/sh\necho hello from a script in /tmp\n' > /tmp/hello.sh; chmod +x /tmp/hello.sh
echo "### before: /tmp/true -> $(/tmp/true && echo ok)"
$B prog load noexec_tmp.bpf.o /sys/fs/bpf/noexec autoattach && echo "loaded and attached"
$B prog show pinned /sys/fs/bpf/noexec | head -2
$B link list | grep -A1 lsm
cat /sys/kernel/tracing/trace_pipe > /tmp/trace.txt &
T=$!
echo "### after:"
/tmp/true; echo "  /tmp/true: exit $?"
/tmp/hello.sh; echo "  /tmp/hello.sh: exit $?"
sh /tmp/hello.sh; echo "  sh /tmp/hello.sh: exit $?   (exec'd file is /usr/bin/sh, the script is only read)"
/usr/bin/true; echo "  /usr/bin/true: exit $?"
cp /tmp/true /root/true && /root/true; echo "  /root/true (a copy): exit $?"
sleep 2; kill $T
echo "### trace_pipe:"; grep -o "denied exec.*" /tmp/trace.txt
echo "### stats map [allowed, denied]:"; $B map dump name stats | grep -E "key|value" | paste - -
rm /sys/fs/bpf/noexec; sleep 1
echo "### after unpinning: /tmp/true -> $(/tmp/true && echo ok)"
