#!/bin/sh
# bench.sh - median run time of each binary with hyperfine (3 warm-up runs, at least 10 timed runs)
for b in fib sieve matmul collatz; do
  hyperfine -N -w 3 -m 10 --export-json $b.json ./$b.stack ./$b.tcO0 ./$b.tcO1 ./$b.gccO0 ./$b.gccO2 > /dev/null 2>&1
  python3 -c "
import json; r = json.load(open('$b.json'))['results']
print('$b'.ljust(8) + ''.join(('%.0f ms' % (x['median'] * 1000)).rjust(10) for x in r))"
done
