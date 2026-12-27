#!/usr/bin/python3
# evil.py - a hostile DNS server: answers every query with a deliberately malformed reply.
# Usage: sudo ip netns exec b ./evil.py ADDR KIND     KIND = loop | outside | wrongid | txt
import socket, struct, sys

addr, kind = sys.argv[1], sys.argv[2]
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind((addr, 53))
while True:
    q, peer = s.recvfrom(512)
    qid = q[:2] if kind != "wrongid" else bytes([q[0] ^ 0xff, q[1]])
    header = qid + struct.pack(">HHHHH", 0x8580, 1, 1, 0, 0)       # response, aa, rd, ra; 1 question, 1 answer
    question = q[12:]                                              # echo the question unchanged
    at = 12 + len(question)                                        # offset where the answer's name starts
    if kind == "txt":                                              # a TXT string longer than its record
        answer = b"\xc0\x0c" + struct.pack(">HHIH", 16, 1, 60, 4) + bytes([200]) + b"abc"
        s.sendto(header + question + answer, peer)
        continue
    if kind == "loop":
        name = struct.pack(">H", 0xC000 | at)                      # a pointer to itself
    else:
        name = struct.pack(">H", 0xC000 | 0x3FFF)                  # a pointer far past the end
    answer = name + struct.pack(">HHIH", 1, 1, 60, 4) + bytes([6, 6, 6, 6])
    s.sendto(header + question + answer, peer)
