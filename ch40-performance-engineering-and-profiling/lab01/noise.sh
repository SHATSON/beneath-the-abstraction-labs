#!/bin/sh
# noise.sh - Lab 1: the same benchmark under six conditions, 40 runs each
# A busy loop pinned to CPU 1 plays the part of a noisy neighbour.
gcc -O2 -o work work.c
H="hyperfine -N -w 3 -r 40 --style none"
neighbour() { taskset -c 1 sh -c 'while :; do :; done' > /dev/null 2>&1 & echo $!; }
for w in cpu mem; do
    $H --export-json $w-1-default.json "./work $w" > /dev/null
    $H --export-json $w-2-pinned.json "taskset -c 0 ./work $w" > /dev/null
    N=$(neighbour)
    $H --export-json $w-3-neighbour.json "./work $w" > /dev/null
    $H --export-json $w-4-neighbour-other-cpu.json "taskset -c 0 ./work $w" > /dev/null
    $H --export-json $w-5-neighbour-same-cpu.json "taskset -c 1 ./work $w" > /dev/null
    kill $N
    $H --export-json $w-6-aslr-off.json "setarch -R taskset -c 0 ./work $w" > /dev/null
done
python3 stats.py cpu-*.json mem-*.json
