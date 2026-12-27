#!/usr/bin/env python3
"""makepng.py - write a tiny valid PNG using only the standard library.
Usage: python3 makepng.py out.png
"""
import struct
import sys
import zlib


def chunk(ctype: bytes, data: bytes) -> bytes:
    # length (big-endian u32) | type | data | CRC-32 over type+data
    crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)


def main() -> None:
    width, height = 4, 2
    # IHDR: width, height, bit depth 8, colour type 2 (RGB),
    # compression 0, filter 0, interlace 0
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    rows = b""
    for y in range(height):
        rows += b"\x00"  # filter type 0 (None) at the start of each row
        for x in range(width):
            rows += bytes((255 * x // (width - 1), 0, 255 * y // (height - 1)))
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", ihdr)
    png += chunk(b"tEXt", b"Comment\x00Beneath the Abstraction")
    png += chunk(b"IDAT", zlib.compress(rows))
    png += chunk(b"IEND", b"")
    with open(sys.argv[1], "wb") as f:
        f.write(png)


if __name__ == "__main__":
    main()
