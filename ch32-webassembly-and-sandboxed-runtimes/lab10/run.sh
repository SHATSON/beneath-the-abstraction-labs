#!/bin/sh
# run.sh - run 33 integer-heavy spec test files (from the wg-2.0 tag of the spec repository)
T=../spec-wg2/test/core; t0=$(date +%s.%N)
python3.12 spec.py $T i32 i64 int_exprs int_literals fac br br_if br_table loop block \
  call call_indirect local_get local_set local_tee return select nop stack unreachable labels \
  forward switch func memory address load store memory_grow memory_fill memory_size endianness global
echo "elapsed: $(echo "$(date +%s.%N) - $t0" | bc) s"
echo "### the same function in two engines: count_primes(100000) from Lab 2's sieve.wasm"
python3.12 -c "
import time, miniwasm as w
i = w.Instance(w.Module(open('../lab02/sieve.wasm', 'rb').read()), {})
t = time.perf_counter(); r = i.invoke('count_primes', [100000]); dt = time.perf_counter() - t
print(f'miniwasm (Python):           {dt * 1000:8.1f} ms  result {r[0]}')"
python3.12 -c "
import time, wasmtime
s = wasmtime.Store(); f = wasmtime.Instance(s, wasmtime.Module.from_file(s.engine, '../lab02/sieve.wasm'), []).exports(s)['count_primes']
t = time.perf_counter(); r = f(s, 100000); dt = time.perf_counter() - t
print(f'wasmtime (Cranelift code):   {dt * 1000:8.3f} ms  result {r}')"
