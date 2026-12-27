#!/bin/sh
# run.sh - build natively and for Wasm, run all four, find the bug, fix it, and time the results.
sh build.sh
echo "### first runs, N = 1000000 (the correct answer is 78498)"
for p in ./primes ./primes-rs "wasmtime primes.wasm" "wasmtime primes-rs.wasm"; do
  echo "\$ $p 1000000"; $p 1000000 2>&1 | grep -vE "^\s+[0-9]+: +0x|^note|^$" | head -6
done
echo "### the Rust build with overflow checks turned on"
rustc-1.97 --target wasm32-wasip1 -C overflow-checks=on -O primes.rs -o primes-rs-checked.wasm
wasmtime primes-rs-checked.wasm 1000000 2>&1 | grep -A1 panicked
echo "### after the fix"
clang --target=wasm32-wasi -O2 -o primes_fixed.wasm primes_fixed.c
rustc-1.97 -O --target wasm32-wasip1 primes_fixed.rs -o primes_fixed-rs.wasm
clang -O2 -o primes_fixed primes_fixed.c
for p in "wasmtime primes_fixed.wasm" "wasmtime primes_fixed-rs.wasm"; do echo "\$ $p 10000000"; $p 10000000; done
echo "### speed, N = 10000000: native, Wasmtime without and with its compilation cache, precompiled"
wasmtime compile primes_fixed.wasm -o primes_fixed.cwasm
hyperfine -N --warmup 2 --runs 10 --style basic --export-markdown times.md \
  "./primes_fixed 10000000" "wasmtime run -C cache=n primes_fixed.wasm 10000000" \
  "wasmtime primes_fixed.wasm 10000000" \
  "wasmtime run --allow-precompiled primes_fixed.cwasm 10000000" 2>&1 | grep -E "Benchmark|Time|±"
cat times.md
