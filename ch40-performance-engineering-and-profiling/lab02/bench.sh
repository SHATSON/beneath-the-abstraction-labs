#!/bin/sh
# bench.sh - Lab 2: four ways to count the lines containing "needle" in a 200 MB file, warm cache
# --output=pipe: GNU grep stops at the first match when its output is /dev/null, hyperfine's default
G=/usr/bin/grep                                   # GNU grep, by full path
hyperfine -N --output=pipe -w 3 -r 30 --export-json warm.json \
    "$G -c needle corpus.txt" \
    "env LC_ALL=C $G -c needle corpus.txt" \
    "$G -c -E 'ne+dle' corpus.txt" \
    "rg -c needle corpus.txt"
# cold cache: drop the page cache before every run (needs root; hyperfine runs --prepare through a shell)
hyperfine --output=pipe -w 1 -r 10 --export-json cold.json --prepare 'sync; echo 3 > /proc/sys/vm/drop_caches' \
    "$G -c needle corpus.txt" "rg -c needle corpus.txt"
