#!/usr/bin/env python3
"""bin2hex.py - turn a raw binary into one 32-bit little-endian word per line for $readmemh.
Usage: bin2hex.py in.bin out.hex [words]   (pads with zeros to 'words' words, default 16384)"""
import sys
data = open(sys.argv[1], "rb").read()
words = int(sys.argv[3]) if len(sys.argv) > 3 else 16384
if len(data) > 4 * words:
    sys.exit("program too big: %d bytes > %d" % (len(data), 4 * words))
data += b"\0" * (4 * words - len(data))
with open(sys.argv[2], "w") as f:
    for i in range(0, len(data), 4):
        f.write("%08x\n" % int.from_bytes(data[i:i + 4], "little"))
