#!/bin/sh
# build.sh - build both programs natively and for WebAssembly, then compare file sizes.
set -e
clang -O2 -o primes primes.c
clang --target=wasm32-wasi -O2 -o primes.wasm primes.c
rustc-1.97 -O primes.rs -o primes-rs
rustc-1.97 -O --target wasm32-wasip1 primes.rs -o primes-rs.wasm
for f in primes primes.wasm primes-rs primes-rs.wasm; do printf "%-16s %9d bytes  %s\n" $f $(stat -c %s $f) "$(file -b $f | cut -c1-60)"; done
echo "### after removing debug information and names"
for f in primes.wasm primes-rs.wasm; do cp $f s-$f; wasm-strip s-$f; printf "%-16s %9d bytes\n" s-$f $(stat -c %s s-$f); done
for f in primes primes-rs; do cp $f s-$f; strip s-$f; printf "%-16s %9d bytes\n" s-$f $(stat -c %s s-$f); done
