#!/usr/bin/python3
# server.py - the public server: a STUN server and a rendezvous service on the same UDP port.
#   STUN Binding request  -> Binding success with the sender's public address and port
#   "HELLO name peer"      -> remember name's public endpoint; once peer has said hello too,
#                             tell each one the other's public endpoint ("PEER ip port")
# Usage: ./server.py ADDR PORT
import socket, sys
import stun

s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind((sys.argv[1], int(sys.argv[2])))
seen = {}                                   # name -> (public ip, port) of its HELLO
print("server: listening on %s:%s" % (sys.argv[1], sys.argv[2]), flush=True)
while True:
    data, addr = s.recvfrom(2048)
    if len(data) >= 20 and data[4:8] == stun.MAGIC.to_bytes(4, "big"):
        s.sendto(stun.response(data[8:20], addr[0], addr[1]), addr)
        print("server: STUN request from %s:%d" % addr, flush=True)
    elif data.startswith(b"HELLO "):
        _, name, peer = data.decode().split()
        seen[name] = addr
        print("server: %s says hello from %s:%d, wants %s" % (name, addr[0], addr[1], peer), flush=True)
        if peer in seen:
            for a, b in ((name, peer), (peer, name)):
                s.sendto(("PEER %s %d" % seen[b]).encode(), seen[a])
