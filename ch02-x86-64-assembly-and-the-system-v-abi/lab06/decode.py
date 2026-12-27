#!/usr/bin/env python3
"""decode.py - check your hand decoding of x86-64 machine code with Capstone.
Usage: python3 decode.py            (decodes the built-in exercise list)
       python3 decode.py 48 89 d8   (decodes the bytes you give it)
"""
import sys

from capstone import CS_ARCH_X86, CS_MODE_64, Cs

EXERCISES = [
    "48 89 d8",
    "89 d8",
    "48 8b 44 24 08",
    "48 8d 04 8f",
    "41 ff c0",
    "48 83 ec 18",
    "b8 3c 00 00 00",
    "0f 05",
    "e8 00 00 00 00",
    "66 0f fe c1",
    "c5 f5 fe c2",
    "c3",
]


def decode(hexbytes: str) -> None:
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    code = bytes.fromhex(hexbytes)
    for insn in md.disasm(code, 0x1000):
        raw = " ".join(f"{b:02x}" for b in insn.bytes)
        print(f"{raw:<24} {insn.mnemonic} {insn.op_str}")


if __name__ == "__main__":
    if len(sys.argv) > 1:
        decode("".join(sys.argv[1:]))
    else:
        for ex in EXERCISES:
            decode(ex)
