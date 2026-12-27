#!/bin/sh
# run.sh - build one WIT interface as a C component and a Rust component, inspect them, and
# call both from a Python host and from the wasmtime command line.
set -e
cd c-guest
wit-bindgen c ../wit --world plugin > /dev/null
clang --target=wasm32-wasi -mexec-model=reactor -O2 -o guest.wasm guest.c plugin.c plugin_component_type.o
cd ../rust-guest
cargo-1.97 build -q --release --target wasm32-unknown-unknown
cd ..
wasm-tools component new c-guest/guest.wasm -o c.component.wasm
wasm-tools component new rust-guest/target/wasm32-unknown-unknown/release/rust_guest.wasm -o rust.component.wasm
echo "### sizes: core modules and components"
ls -l c-guest/guest.wasm rust-guest/target/wasm32-unknown-unknown/release/rust_guest.wasm *.component.wasm | awk '{printf "%7d  %s\n", $5, $9}'
echo "### the core module's exports: the canonical ABI, flattened to numbers and pointers"
wasm-tools print c-guest/guest.wasm | grep -E '^\s+\(export'
wasm-tools print c-guest/guest.wasm | grep -E '^\s+\(func \(;(5|6);\)'
echo "### the interface recovered from the C component"
wasm-tools component wit c.component.wasm
echo "### the same, after wasm-strip removed the module's custom sections"
cp c-guest/guest.wasm /tmp/stripped.wasm && wasm-strip /tmp/stripped.wasm
wasm-tools component new /tmp/stripped.wasm -o /tmp/stripped.component.wasm && wasm-tools component wit /tmp/stripped.component.wasm
echo "custom sections in the unstripped module: $(wasm-objdump -h c-guest/guest.wasm | grep -o '"[^"]*"' | tr '\n' ' ')"
echo "### the Python host calls both"
python3.12 host.py
echo "### the wasmtime CLI, with arguments in WAVE syntax"
wasmtime run --invoke 'shout("from the command line")' c.component.wasm
