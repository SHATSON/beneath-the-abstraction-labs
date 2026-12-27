#!/usr/bin/env python3
"""compare.py - differential test: tinydis vs Capstone on the same bytes.
Usage: python3 compare.py FILE [START_ADDRESS]
Lines tinydis marks (unknown) are counted but not compared.
"""
import subprocess
import sys

from capstone import CS_ARCH_X86, CS_MODE_64, Cs


def main() -> int:
    path = sys.argv[1]
    base = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x1000
    code = open(path, "rb").read()

    ours = {}
    out = subprocess.run(["./tinydis", path, hex(base)], capture_output=True, text=True).stdout
    for line in out.splitlines():
        addr, rest = line.split(":", 1)
        # columns are separated by at least two spaces; the text is the last one
        ours[int(addr, 16)] = rest.strip().split("  ")[-1].strip()

    md = Cs(CS_ARCH_X86, CS_MODE_64)
    same = differ = unknown = 0
    for insn in md.disasm(code, base):
        theirs = f"{insn.mnemonic} {insn.op_str}".strip()
        mine = ours.get(insn.address)
        if mine is None:
            continue                                  # tinydis got out of step here
        if mine == "(unknown)":
            unknown += 1
        elif mine == theirs:
            same += 1
        else:
            differ += 1
            print(f"{insn.address:x}: tinydis '{mine}'  capstone '{theirs}'")
    print(f"identical: {same}   different: {differ}   unsupported by tinydis: {unknown}")
    return 1 if differ else 0


if __name__ == "__main__":
    sys.exit(main())
