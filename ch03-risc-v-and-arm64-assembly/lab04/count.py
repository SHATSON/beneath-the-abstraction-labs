#!/usr/bin/env python3
"""count.py - count instructions and bytes per function in an object file.
Usage: python3 count.py PREFIX FILE.o     (PREFIX = riscv64-linux-gnu, aarch64-linux-gnu, ...)
"""
import re
import subprocess
import sys

prefix, obj = sys.argv[1], sys.argv[2]

# Global function symbols, sorted by address.
syms = []
for line in subprocess.run([f"{prefix}-nm", "-n", obj], capture_output=True, text=True).stdout.splitlines():
    addr, kind, name = line.split()
    if kind == "T":
        syms.append((int(addr, 16), name))

# Every instruction line looks like "   1a:\t<hex bytes>\t<mnemonic> ...".
insns = []
dump = subprocess.run([f"{prefix}-objdump", "-d", obj], capture_output=True, text=True).stdout
for line in dump.splitlines():
    m = re.match(r"\s+([0-9a-f]+):\t([0-9a-f ]+?)\s*\t", line)
    if m:
        nbytes = len(m.group(2).replace(" ", "")) // 2
        insns.append((int(m.group(1), 16), nbytes))

for i, (start, name) in enumerate(syms):
    end = syms[i + 1][0] if i + 1 < len(syms) else float("inf")
    inside = [n for a, n in insns if start <= a < end]
    print(f"{name:<12} {len(inside):3d} instructions {sum(inside):4d} bytes")
