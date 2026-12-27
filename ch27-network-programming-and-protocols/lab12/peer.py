#!/usr/bin/python3
# peer.py - a peer-to-peer chat client that traverses NAT by UDP hole punching.
#  1. ask the STUN server which public address our socket appears to have
#  2. say HELLO to the rendezvous server and learn the peer's public address
#  3. both peers send to each other's public address until a packet gets through
#  4. chat directly; the server is no longer involved
# Usage: ./peer.py NAME PEERNAME SERVER_IP SERVER_PORT MESSAGE...
import socket, sys, time
import stun

name, peername, srv = sys.argv[1], sys.argv[2], (sys.argv[3], int(sys.argv[4]))
messages = sys.argv[5:]
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("0.0.0.0", 50000))
s.settimeout(0.2)
local = s.getsockname()

req, tid = stun.request()
s.sendto(req, srv)
public = stun.parse_response(s.recv(2048), tid)
probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
probe.connect(srv)                                   # no packet is sent; just picks the source address
print("%s: local %s:%d, public (STUN) %s:%d" % (name, probe.getsockname()[0], local[1], *public), flush=True)

s.sendto(("HELLO %s %s" % (name, peername)).encode(), srv)
while True:
    try:
        data, addr = s.recvfrom(2048)
    except socket.timeout:
        s.sendto(("HELLO %s %s" % (name, peername)).encode(), srv)      # the server may not have it yet
        continue
    if data.startswith(b"PEER "):
        _, ip, port = data.decode().split()
        peer = (ip, int(port))
        break
print("%s: peer %s is at %s:%d, punching" % (name, peername, *peer), flush=True)

start, connected, got = time.time(), False, 0
while time.time() - start < 10 and (not connected or got < len(messages)):
    if not connected:
        s.sendto(b"PUNCH " + name.encode(), peer)
    try:
        data, addr = s.recvfrom(2048)
    except socket.timeout:
        continue
    if addr != peer:
        continue                                                  # only the peer from now on
    if data.startswith(b"PUNCH") and not connected:
        connected = True
        print("%s: hole punched after %.2f s, direct path to %s:%d" % (name, time.time() - start, *addr), flush=True)
        s.sendto(b"PUNCH " + name.encode(), peer)                 # make sure the peer hears us too
        for m in messages:
            s.sendto(("MSG " + m).encode(), peer)
    elif data.startswith(b"MSG "):
        got += 1
        print("%s: received \"%s\" from %s:%d" % (name, data[4:].decode(), *addr), flush=True)
if not connected:
    print("%s: no direct path after 10 s; a relay (TURN) would be needed" % name, flush=True)
