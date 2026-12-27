#!/usr/bin/python3
# routers.py - two LANs joined by a chain of two routers, with static routes.
#   h1 10.1.0.10/24 -- r1 -- 10.12.0.0/30 -- r2 -- h2 10.2.0.10/24
# Run: sudo ./routers.py [noroute]    ("noroute" leaves out r2's route back to 10.1.0.0/24)
import sys
from mininet.net import Mininet
from mininet.node import Node
from mininet.log import setLogLevel

class Router(Node):
    """A Mininet host with IP forwarding turned on."""
    def config(self, **params):
        super().config(**params)
        self.cmd("sysctl -q -w net.ipv4.ip_forward=1")

def run(noroute):
    net = Mininet(controller=None)
    h1 = net.addHost("h1", ip="10.1.0.10/24", defaultRoute="via 10.1.0.1")
    h2 = net.addHost("h2", ip="10.2.0.10/24", defaultRoute="via 10.2.0.1")
    r1 = net.addHost("r1", cls=Router, ip="10.1.0.1/24")
    r2 = net.addHost("r2", cls=Router, ip="10.2.0.1/24")
    net.addLink(h1, r1, intfName2="r1-eth0", params2={"ip": "10.1.0.1/24"})
    net.addLink(h2, r2, intfName2="r2-eth0", params2={"ip": "10.2.0.1/24"})
    net.addLink(r1, r2, intfName1="r1-eth1", params1={"ip": "10.12.0.1/30"},
                intfName2="r2-eth1", params2={"ip": "10.12.0.2/30"})
    net.start()
    r1.cmd("ip route add 10.2.0.0/24 via 10.12.0.2")
    if not noroute:
        r2.cmd("ip route add 10.1.0.0/24 via 10.12.0.1")
    for node in (r1, r2):
        print(f"--- routing table of {node.name}\n" + node.cmd("ip route"), end="")
    print("--- h1 ping h2\n" + h1.cmd("ping -c 3 -W 1 10.2.0.10 | tail -3"), end="")
    print("--- h1 traceroute h2\n" + h1.cmd("traceroute -n -q 1 -w 1 -m 5 10.2.0.10"), end="")
    # capture on both sides of r2 while h1 pings once
    r2.cmd("tcpdump -i r2-eth1 -e -n -v -c 1 icmp > /tmp/r2-in.txt 2>/dev/null &")
    r2.cmd("tcpdump -i r2-eth0 -e -n -v -c 1 icmp > /tmp/r2-out.txt 2>/dev/null &")
    h1.cmd("sleep 1; ping -c 1 -W 1 10.2.0.10")
    h1.cmd("sleep 1")
    print("--- r2-eth1 (arriving from r1)\n" + open("/tmp/r2-in.txt").read(), end="")
    print("--- r2-eth0 (leaving towards h2)\n" + open("/tmp/r2-out.txt").read(), end="")
    if noroute:
        print("--- r2 counters\n" + r2.cmd("nstat -az IpExtInNoRoutes IpOutNoRoutes IpForwDatagrams | grep -v kernel"), end="")
        print("--- h2 counters\n" + h2.cmd("nstat -az IcmpInEchos IcmpOutEchoReps | grep -v kernel"), end="")
    net.stop()

if __name__ == "__main__":
    setLogLevel("warning")
    run("noroute" in sys.argv)
