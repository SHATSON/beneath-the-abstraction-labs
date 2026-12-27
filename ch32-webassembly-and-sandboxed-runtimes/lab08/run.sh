#!/bin/sh
# run.sh - start-up time and memory: the same program as a native process, as Wasm in two
# runtimes, and as a container; then the cost of a fresh instance inside one process.
gcc -O2 -Wall -o peak peak.c
clang -O2 -o primes_native primes_fixed.c
clang --target=wasm32-wasi -O2 -o primes.wasm primes_fixed.c
wasmtime compile primes.wasm -o primes.cwasm
/home/claude/ch32/wamr/wamr-compiler/build/wamrc -o primes.aot primes.wasm > /dev/null
IW=/home/claude/ch32/wamr/build-default/iwasm
for N in 1000 10000000; do
  echo "### N = $N"
  cd bundle && python3.12 -c "
import json; c = json.load(open('config.json')); c['process']['args'] = ['/bin/primes', '$N']; json.dump(c, open('config.json', 'w'), indent=1)" && cd ..
  hyperfine -N --warmup 3 --runs 20 --style basic --export-markdown t$N.md \
    "./primes_native $N" "wasmtime run --allow-precompiled primes.cwasm $N" \
    "$IW primes.aot $N" "$IW --interp primes.wasm $N" "runc run -b bundle c$N" > /dev/null 2>&1
  cat t$N.md
  echo "peak memory:"
  for c in "./primes_native $N" "wasmtime run --allow-precompiled primes.cwasm $N" "$IW primes.aot $N" "runc run -b bundle m$N"; do
    printf "  %-64s" "$c"; ./peak $c 2>&1 >/dev/null | sed 's/^ *//'
  done
done
echo "### a fresh instance inside a running process"
python3.12 inst.py
