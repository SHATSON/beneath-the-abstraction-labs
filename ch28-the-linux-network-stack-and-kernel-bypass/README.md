# Chapter 28: The Linux Network Stack and Kernel Bypass

Source files for the labs in chapter 28 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab02 — Lab 2: inspecting and tuning devices with ethtool (Foundation)

- `lab02/offload.sh`

## lab03 — Lab 3: emulating a WAN, and what loss and delay do to TCP (Foundation)

- `lab03/sweep.sh`

## lab04 — Lab 4: shaping traffic with HTB, and finding the bufferbloat (Core)

- `lab04/htb.sh`
- `lab04/latency.sh`

## lab05 — Lab 5: a stateful firewall and NAT router with nftables (Core)

- `lab05/net.sh`

## lab06 — Lab 6: a multi-host overlay with veth, bridges and VXLAN, and its MTU trap (Core)

- `lab06/overlay.sh`

## lab07 — Lab 7: Open vSwitch and OpenFlow, stateless and stateful (Core)

- `lab07/ovs.sh`

## lab08 — Lab 8: packets per second, with a generator of our own (Core)

- `lab08/blast.c`
- `lab08/run.sh`

## lab09 — Lab 9: XDP drop and redirect, measured honestly (Challenge)

- `lab09/fwd-load.sh`
- `lab09/three.sh`
- `lab09/xdp_count.c`
- `lab09/xdp_fwd.c`

## lab10 — Lab 10: an AF_XDP packet processor (Challenge)

- `lab10/rxrun.sh`
- `lab10/udp_count.c`
- `lab10/xsk_count.c`

## lab11 — Lab 11: a DPDK forwarder on virtual devices, against the kernel (Challenge)

- `lab11/fwd.c`

## lab12 — Lab 12: a layer-4 load balancer in XDP (Challenge)

- `lab12/lb-load.sh`
- `lab12/lbnet.sh`
- `lab12/xdp_lb.c`
