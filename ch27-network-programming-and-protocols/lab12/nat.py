#!/usr/bin/python3
# nat.py - two peers behind two NATs, a public STUN/rendezvous server, and an "Internet" router.
#   h1 192.168.1.10 -- r1 (NAT, public 198.51.100.1) --+
#                                                      inet -- server 192.0.2.10
#   h2 192.168.1.10 -- r2 (NAT, public 203.0.113.2) ---+
# Both peers have the SAME private address, as two home networks often do.
# Run: sudo ./nat.py [symmetric] [nofirewall]
#   symmetric:  the NATs pick a random public port for every new flow
#   nofirewall: leave out the rule that drops unsolicited packets to the routers
import sys, time
from mininet.net import Mininet
from mininet.node import Node
from mininet.log import setLogLevel

class Router(Node):
    def config(self, **params):
        super().config(**params)
        self.cmd("sysctl -q -w net.ipv4.ip_forward=1")

def run(symmetric):
    net = Mininet(controller=None)
    h1 = net.addHost("h1", ip="192.168.1.10/24", defaultRoute="via 192.168.1.1")
    h2 = net.addHost("h2", ip="192.168.1.10/24", defaultRoute="via 192.168.1.1")
    srv = net.addHost("srv", ip="192.0.2.10/24", defaultRoute="via 192.0.2.254")
    r1 = net.addHost("r1", cls=Router, ip=None)
    r2 = net.addHost("r2", cls=Router, ip=None)
    inet = net.addHost("inet", cls=Router, ip=None)
    net.addLink(h1, r1, params2={"ip": "192.168.1.1/24"})
    net.addLink(h2, r2, params2={"ip": "192.168.1.1/24"})
    net.addLink(r1, inet, params1={"ip": "198.51.100.1/24"}, params2={"ip": "198.51.100.254/24"})
    net.addLink(r2, inet, params1={"ip": "203.0.113.2/24"}, params2={"ip": "203.0.113.254/24"})
    net.addLink(srv, inet, params2={"ip": "192.0.2.254/24"})
    net.start()
    r1.cmd("ip route add default via 198.51.100.254")
    r2.cmd("ip route add default via 203.0.113.254")
    for r in (r1, r2):
        out = r.intfNames()[1]            # the interface towards the Internet
        r.cmd("iptables -t nat -A POSTROUTING -o %s -j MASQUERADE %s" % (out, "--random-fully" if symmetric else ""))
        # Like a home router's firewall: drop unsolicited packets from the Internet addressed to
        # the router itself, so that they never become conntrack entries (see step 6).
        if "nofirewall" not in sys.argv:
            r.cmd("iptables -A INPUT -i %s -m conntrack --ctstate NEW -j DROP" % out)
    srv.cmd("./server.py 192.0.2.10 3478 > /tmp/srv.log 2>&1 &")
    inet.cmd("tcpdump -i any -n udp > /tmp/inet.log 2>/dev/null &")
    time.sleep(1)
    h1.cmd("./peer.py alice bob 192.0.2.10 3478 'hi bob' 'this goes straight through two NATs' > /tmp/h1.log 2>&1 &")
    h2.cmd("./peer.py bob alice 192.0.2.10 3478 'hello alice' > /tmp/h2.log 2>&1 &")
    time.sleep(12)
    for f in ("h1", "h2", "srv"):
        print("--- %s\n%s" % (f, open("/tmp/%s.log" % f).read()), end="")
    for r in (r1, r2):
        print("--- NAT table of %s\n%s" % (r.name, r.cmd("conntrack -L -p udp 2>/dev/null | grep 50000 | sed 's/ \\[ASSURED\\]//; s/ mark=0 use=1//'")), end="")
    inet.cmd("pkill tcpdump")
    direct = [l for l in open("/tmp/inet.log") if "3478" not in l]
    print("--- UDP packets between the peers seen by the Internet router (first 8)\n" + "".join(direct[:8]), end="")
    net.stop()

if __name__ == "__main__":
    setLogLevel("warning")
    run("symmetric" in sys.argv)
