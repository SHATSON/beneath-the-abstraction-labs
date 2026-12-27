#!/bin/sh
# inspect.sh - take Wasm binaries apart with WABT: the hand-written fib.wasm byte by byte,
# a freestanding C function, and the full WASI program from Lab 1.
echo "### the first 48 bytes of ../lab03/fib.wasm"; od -A x -t x1 -N 48 ../lab03/fib.wasm
echo "### wat2wasm -v annotates every byte it writes (header, type and import sections)"
wat2wasm -v ../lab03/fib.wat -o /dev/null 2>&1 | sed -n '1,/FIXUP section size/p;/section "Import"/,/import signature index/p'
echo "### sieve.wasm: a freestanding C function (no libc)"
clang --target=wasm32 -O2 -nostdlib -mbulk-memory -Wl,--no-entry -Wl,--export=count_primes -o sieve.wasm sieve.c
echo "size: $(stat -c %s sieve.wasm) bytes"; wasm-objdump -h sieve.wasm | tail -n +5
wasm-objdump -d sieve.wasm | tail -n +5
echo "### the same function, decompiled by wasm-decompile"; wasm-decompile sieve.wasm
echo "### primes.wasm (Lab 1, C with wasi-libc): section headers"; wasm-objdump -h ../lab01/primes.wasm | tail -n +5
echo "### its imports: the program's entire interface to the outside world"
wasm-objdump -x -j Import ../lab01/primes.wasm | tail -n +6
echo "### its exports"; wasm-objdump -x -j Export ../lab01/primes.wasm | tail -n +6
