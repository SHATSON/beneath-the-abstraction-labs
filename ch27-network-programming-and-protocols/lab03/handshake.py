#!/usr/bin/python3 -W ignore
# handshake.py - complete a TCP handshake and send data with hand-made packets.
# The kernel in namespace a must be stopped from resetting the connection it knows nothing about:
#   sudo ip netns exec a iptables -A OUTPUT -p tcp --tcp-flags RST RST --sport 40001 -j DROP
from scapy.all import IP, TCP, sr1, send, conf

conf.verb = 0
ip = IP(dst="10.0.0.2")
syn = TCP(sport=40001, dport=7000, flags="S", seq=1000)
synack = sr1(ip / syn, timeout=2)
print("got", synack[TCP].flags, "server ISN", synack[TCP].seq)

ack = TCP(sport=40001, dport=7000, flags="A", seq=1001, ack=synack[TCP].seq + 1)
send(ip / ack)                                   # handshake complete
data = b"typed by hand\n"
reply = sr1(ip / TCP(sport=40001, dport=7000, flags="PA", seq=1001, ack=synack[TCP].seq + 1) / data, timeout=2)
print("server acknowledged up to", reply[TCP].ack, "= 1001 +", reply[TCP].ack - 1001, "bytes")
send(ip / TCP(sport=40001, dport=7000, flags="FA", seq=1001 + len(data), ack=synack[TCP].seq + 1))
