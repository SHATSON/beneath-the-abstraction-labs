#!/usr/bin/python3
# craft.py - build ARP, ICMP and TCP packets by hand with Scapy and send them from namespace a.
# Run: sudo ip netns exec a ./craft.py
from scapy.all import ARP, Ether, IP, ICMP, TCP, srp1, sr1, conf

conf.verb = 0
iface = "veth-a"

# 1. ARP: who has 10.0.0.2? Broadcast at layer 2, answer comes back unicast.
ans = srp1(Ether(dst="ff:ff:ff:ff:ff:ff") / ARP(op="who-has", pdst="10.0.0.2"), iface=iface, timeout=2)
print("ARP reply:", ans[ARP].psrc, "is at", ans[ARP].hwsrc)

# 2. ICMP echo request with our own identifier, sequence number and payload
ans = sr1(IP(dst="10.0.0.2", ttl=7) / ICMP(id=0x1234, seq=1) / b"lab3 payload", timeout=2)
print("ICMP reply: type", ans[ICMP].type, "id", hex(ans[ICMP].id), "seq", ans[ICMP].seq,
      "ttl", ans[IP].ttl, "payload", bytes(ans[ICMP].payload))

# 3. TCP SYN to an open port and to a closed port
for port in (7000, 7001):
    ans = sr1(IP(dst="10.0.0.2") / TCP(sport=40000, dport=port, flags="S", seq=1000,
                                       options=[("MSS", 1460)]), timeout=2)
    print(f"SYN to port {port}: reply flags {ans[TCP].flags}, seq {ans[TCP].seq}, ack {ans[TCP].ack}",
          "options", ans[TCP].options)
