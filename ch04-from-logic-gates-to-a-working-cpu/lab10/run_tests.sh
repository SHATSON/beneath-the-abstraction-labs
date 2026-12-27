#!/bin/sh
# run_tests.sh - build every rv32ui test against env/ and run it on the core.
# Usage: ./run_tests.sh [simulator]   (default: ./obj_dir/vsingle)
SIM=${1:-./obj_dir/vsingle}
ISA=riscv-tests/isa
mkdir -p build
pass=0; fail=0; failed=""
for src in $ISA/rv32ui/*.S; do
    t=$(basename $src .S)
    case $t in ma_data) continue ;; esac         # needs misaligned-access traps; we have none
    riscv64-unknown-elf-gcc -march=rv32i_zicsr_zifencei -mabi=ilp32 -nostdlib -nostartfiles \
        -Wl,--no-warn-rwx-segments -I env -I $ISA/macros/scalar -T env/link.ld \
        -o build/$t.elf $src || { fail=$((fail+1)); failed="$failed $t(build)"; continue; }
    riscv64-unknown-elf-objcopy -O binary build/$t.elf build/$t.bin
    python3 bin2hex.py build/$t.bin build/$t.hex
    out=$($SIM +hex=build/$t.hex | grep '^\[exit')
    case "$out" in
        "[exit code 0 "*) pass=$((pass+1)) ;;
        *) fail=$((fail+1)); failed="$failed $t:${out}" ;;
    esac
done
echo "passed $pass, failed $fail"
[ -n "$failed" ] && echo "failures:$failed"
[ $fail -eq 0 ]
