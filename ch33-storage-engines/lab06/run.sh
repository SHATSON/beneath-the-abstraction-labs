#!/bin/sh
# run.sh - correctness tests (tiny nodes, then real 4 KiB nodes), then the benchmark
gcc -O2 -Wall -DSMALL -o test_small test.c && ./test_small 400000
gcc -O2 -Wall -o test test.c && ./test 1000000
gcc -O2 -Wall -o bench bench.c && ./bench
