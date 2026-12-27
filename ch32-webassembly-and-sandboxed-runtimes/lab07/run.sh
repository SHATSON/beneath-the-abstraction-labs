#!/bin/sh
# run.sh - build one program several ways, optimize with Binaryen's wasm-opt, compare size
# and speed under Wasmtime.
F="--enable-bulk-memory --enable-sign-ext --enable-mutable-globals --enable-nontrapping-float-to-int"
clang --target=wasm32-wasi -O0 -o p-O0.wasm primes_fixed.c
clang --target=wasm32-wasi -O2 -o p-O2.wasm primes_fixed.c
for f in p-O0.wasm p-O2.wasm; do wasm-strip $f; done
echo "### wasm-opt without feature flags (wasm-strip removed the target_features section)"
wasm-opt -O3 p-O0.wasm -o /dev/null 2>&1 | grep -E "^\[wasm-validator|^Fatal" | head -2
wasm-opt $F -O3 p-O0.wasm -o p-O0+wasmopt-O3.wasm
wasm-opt $F -Oz p-O2.wasm -o p-O2+wasmopt-Oz.wasm
wasm-opt $F -O3 p-O2.wasm -o p-O2+wasmopt-O3.wasm
(cd /tmp && emcc -O2 -sSTANDALONE_WASM $OLDPWD/primes_fixed.c -o $OLDPWD/p-emcc-O2.wasm 2>/dev/null)
echo "### sizes"
for f in p-O0.wasm p-O0+wasmopt-O3.wasm p-O2.wasm p-O2+wasmopt-Oz.wasm p-O2+wasmopt-O3.wasm p-emcc-O2.wasm; do
  printf "%7d bytes  %-24s %s\n" $(stat -c %s $f) $f "$(wasm-opt $F --metrics $f 2>/dev/null | awk '/^ *\[total\]/ {print "instructions: " $3; exit}')"
done
echo "### one function on its own: count_primes from Lab 2, at -O0, -O0 + wasm-opt -O3, and -O2"
for o in O0 O2; do clang --target=wasm32 -$o -nostdlib -mbulk-memory -Wl,--no-entry -Wl,--export=count_primes -o s-$o.wasm sieve.c; done
wasm-opt $F -O3 s-O0.wasm -o s-O0+wasmopt-O3.wasm
m() { wasm-opt $F --metrics $1 2>/dev/null | awk -v k="$2" '$1 == k {print $3}'; }
for f in s-O0.wasm s-O0+wasmopt-O3.wasm s-O2.wasm; do
  printf "  %-22s %4d bytes  %4d instructions  %3d loads  %3d stores\n" $f $(stat -c %s $f) $(m $f "[total]") $(m $f Load) $(m $f Store)
done
echo "### the start of count_primes at -O0: every C variable lives in a stack frame in linear memory"
wasm2wat s-O0.wasm | sed -n '/func \$count_primes/,$p' | sed -n '3,16p'
hyperfine -N --warmup 2 --runs 10 --style basic "wasmtime --invoke count_primes s-O0.wasm 1000000" \
  "wasmtime --invoke count_primes s-O0+wasmopt-O3.wasm 1000000" "wasmtime --invoke count_primes s-O2.wasm 1000000" 2>&1 | grep -E "Benchmark|Time"
echo "### speed, N = 10000000 (Wasmtime's cache on, so this is mostly execution)"
for f in p-O0.wasm p-O0+wasmopt-O3.wasm p-O2.wasm p-O2+wasmopt-O3.wasm p-emcc-O2.wasm; do wasmtime $f 10 > /dev/null; done
hyperfine -N --warmup 2 --runs 10 --style basic --export-markdown times.md \
  "wasmtime p-O0.wasm 10000000" "wasmtime p-O0+wasmopt-O3.wasm 10000000" \
  "wasmtime p-O2.wasm 10000000" "wasmtime p-O2+wasmopt-O3.wasm 10000000" \
  "wasmtime p-emcc-O2.wasm 10000000" > /dev/null 2>&1
cat times.md
