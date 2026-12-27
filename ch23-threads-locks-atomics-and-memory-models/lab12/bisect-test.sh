#!/bin/sh
# bisect-test.sh - build this musl revision, run keyrace three times.
# Exit 0 = good (no spurious EAGAIN), 1 = bad, 125 = cannot build (skip).
P=/tmp/musl-bisect
rm -rf $P
make distclean >/dev/null 2>&1
./configure --prefix=$P --disable-shared CFLAGS=-O2 >/dev/null 2>&1 || exit 125
make -j2 >/dev/null 2>&1 && make install >/dev/null 2>&1 || exit 125
$P/bin/musl-gcc -O2 -static -o /tmp/keyrace-bisect /home/claude/ch23/lab12/keyrace.c || exit 125
for i in 1 2 3; do /tmp/keyrace-bisect >/dev/null || exit 1; done
exit 0
