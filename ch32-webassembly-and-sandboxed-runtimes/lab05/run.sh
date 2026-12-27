#!/bin/sh
# run.sh - build the plugins and the host, then run every plugin on two inputs.
set -e
cd plugins
clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -Wl,--export-dynamic -o upper.wasm upper.c
clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -Wl,--export-dynamic -o greedy.wasm greedy.c
(cd rot13 && rustc-1.97 --target wasm32-unknown-unknown -O --crate-type cdylib lib.rs -o ../rot13.wasm)
wasm-strip rot13.wasm                       # drop 3 MB of debug information from Rust's std
cd ..
gcc -O2 -Wall -Iinclude -o host host.c -Llib -lwasmtime -Wl,-rpath,'$ORIGIN/lib'
echo "### input: Hello, sandboxed world"; ./host plugins "Hello, sandboxed world"
echo "### input: !loop (greedy spins forever)"; ./host plugins '!loop' | grep -A4 greedy
