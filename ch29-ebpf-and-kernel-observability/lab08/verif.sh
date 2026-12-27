#!/bin/sh
# verif.sh - compile each variant and try to load it; print the verifier's (or clang's) verdict.
B=/usr/lib/linux-tools/6.8.0-155-generic/bpftool
for v in 0 1 2 3 4 5 6; do
  echo "### variant $v"
  if ! clang -O2 -g -target bpf -I/usr/include/$(uname -m)-linux-gnu -DV=$v -c verif.bpf.c -o v$v.o 2> cc.err; then
    echo "clang refused:"; grep -E "error|Looks like" cc.err | head -3; continue
  fi
  rm -f /sys/fs/bpf/v$v
  if $B prog load v$v.o /sys/fs/bpf/v$v 2> load.err; then
    echo "loaded: $($B prog show pinned /sys/fs/bpf/v$v | head -1)"
    rm /sys/fs/bpf/v$v
  else
    grep -vE "^libbpf: (prog|-- BEGIN|-- END|failed to load)|^Error: failed to load|^$|processed .* insns" load.err | tail -8
    grep -E "processed .* insns" load.err | head -1
  fi
done
