#!/bin/sh
# run.sh - WAMR in two builds, three execution modes, and an AOT file for a microcontroller.
W=/home/claude/ch32/wamr; S=../lab02/sieve.wasm
MIN=$W/build-min/iwasm; DEF=$W/build-default/iwasm; WAMRC=$W/wamr-compiler/build/wamrc
echo "### the two iwasm builds (text = code, data+bss = static memory)"
size $MIN $DEF | awk 'NR==1 {printf "%9s %9s %9s  %s\n", "text", "data", "bss", "file"} NR>1 {printf "%9d %9d %9d  %s\n", $1, $2, $3, $6}'
echo "### compile ahead of time: for this x86-64 host and for a Cortex-M4 microcontroller"
$WAMRC -o sieve.aot $S > /dev/null && $WAMRC --target=thumbv7em --cpu=cortex-m4 -o sieve-m4.aot $S > /dev/null
ls -l $S sieve.aot sieve-m4.aot | awk '{printf "%6d bytes  %s\n", $5, $9}'
echo "### count_primes(1000000) five ways, with time and peak memory"
gcc -O2 -Wall -o peak peak.c
echo "classic interpreter (minimal build):"; ./peak $MIN --stack-size=8192 --heap-size=0 -f count_primes $S 1000000
echo "fast interpreter (default build):"; ./peak $DEF --interp -f count_primes $S 1000000
echo "AOT-compiled (default build):"; ./peak $DEF -f count_primes sieve.aot 1000000
echo "wasmtime (Cranelift JIT, cached):"; ./peak sh -c "exec wasmtime --invoke count_primes $S 1000000 2>/dev/null"
echo "native C (Lab 1's program, with libc):"; ./peak ../lab01/primes_fixed 1000000
echo "### the smallest memory the minimal build will run it with"
for st in 1024 512 256; do printf "stack %4d bytes: " $st; $MIN --stack-size=$st --heap-size=0 -f count_primes $S 1000 2>&1 | tail -1; done
echo "### where 10 MB of RSS goes: a module that spins forever, inspected through /proc"
printf '(module (memory 1) (func (export "spin") (loop (br 0))))' > spin.wat && wat2wasm spin.wat -o spin.wasm
$MIN --heap-size=0 -f spin spin.wasm & sleep 1; P=$!
grep VmRSS /proc/$P/status
awk '/^[0-9a-f]/ {name = $6} /^Rss:/ {if ($2 > 200) print "  " $2 " kB  " name}' /proc/$P/smaps
kill $P
echo "### the same runs with a 256 KiB thread stack limit"
./peak sh -c "ulimit -s 256; exec $MIN --stack-size=8192 --heap-size=0 -f count_primes $S 1000000"
