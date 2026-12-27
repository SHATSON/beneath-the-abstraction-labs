# runaway.py - one node's clock is 5 s fast. Without a guard its timestamps pull every node's HLC
# 5 s ahead; with a 250 ms max_offset guard the others refuse its messages instead.
from hlc import HLC, ClockSkewError
true_now = 1_000_000_000_000                          # 1000 s, in ns
clocks = [0, 0, 5_000_000_000]                        # node 2 is 5 s fast
for guard in (None, 250_000_000):
    nodes = [HLC(lambda i=i: true_now + clocks[i], max_offset=guard) for i in range(3)]
    for n in nodes: n.now()                           # every node has stamped a local event
    ts = nodes[2].now()                               # node 2 sends to node 0, which forwards to node 1
    try:
        ts = nodes[0].update(ts); ts = nodes[1].update(nodes[0].now())
    except ClockSkewError as e:
        print(f"  node 0 refused node 2's message: {e}")
    ahead = [(n.l - (true_now + clocks[i])) / 1e9 for i, n in enumerate(nodes)]
    label = "no guard" if guard is None else f"guard {guard / 1e6:.0f} ms"
    print(f"{label:>13}: HLC ahead of own clock (s): " + ", ".join(f"node {i} {a:+.3f}" for i, a in enumerate(ahead)))
