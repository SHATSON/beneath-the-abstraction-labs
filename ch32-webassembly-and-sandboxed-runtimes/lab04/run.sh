#!/bin/sh
# run.sh - the same WASI programs with and without capabilities granted.
clang --target=wasm32-wasi -O2 -o files.wasm files.c
rm -rf data && mkdir data && echo "notes kept in the data directory" > data/notes.txt
echo "### 1. no directories granted"; wasmtime files.wasm
echo "### 2. ./data granted as /data, plus one environment variable"
wasmtime run --dir ./data::/data --env HOME=/data files.wasm
echo "  on the host: $(cat data/written-by-wasm.txt)"
echo "### 3. a symbolic link inside ./data that points out of it"
ln -s /etc data/etc-link
cat > link.c <<'C'
#include <stdio.h>
#include <string.h>
#include <errno.h>
int main(void) { FILE *f = fopen("/data/etc-link/hostname", "r");
  printf("open /data/etc-link/hostname -> %s\n", f ? "ok (escaped!)" : strerror(errno)); return 0; }
C
clang --target=wasm32-wasi -O2 -o link.wasm link.c && wasmtime run --dir ./data::/data link.wasm
echo "  (the same path from a native process on the host: $(cat data/etc-link/hostname))"
echo "### 4. the system calls behind it: openat2 on the host, relative to the granted directory"
strace -f -e trace=openat,openat2 -o trace.txt wasmtime run --dir ./data::/data files.wasm > /dev/null
grep -E 'openat\(AT_FDCWD, "./data"|openat2\(9, "[^.]' trace.txt | sed 's/^[0-9]* *//' | cut -c1-150
grep -E 'openat2\(9, "\.\./' trace.txt | sed 's/^[0-9]* *//' | sed 's/{flags=.*resolve=/{... resolve=/'
echo "### 5. a socket server in Wasm, run by WAMR with 127.0.0.1 in its address pool"
W=/home/claude/ch32/wamr; IW=$W/build-default/iwasm
clang --target=wasm32-wasi -O2 -I$W/core/iwasm/libraries/lib-socket/inc -o server.wasm server.c \
  $W/core/iwasm/libraries/lib-socket/src/wasi/wasi_socket_ext.c
$IW --addr-pool=127.0.0.1/32 server.wasm 2 &
sleep 1
for i in 1 2; do curl -s http://127.0.0.1:8080/page$i; done
wait
echo "### 6. no address pool, then binding an address outside the pool"
$IW server.wasm 1 2>&1 | head -1
$IW --addr-pool=127.0.0.1/32 server.wasm 1 0.0.0.0 2>&1 | head -1
