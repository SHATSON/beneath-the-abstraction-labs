# skew_test.py - nodes with skewed, drifting clocks exchange messages that overlap in flight; compare
# physical timestamps, Lamport clocks and HLC on causality, closeness to physical time, counter growth.
import heapq, random
from hlc import HLC
random.seed(45)
N, MSGS, MAX_SKEW_MS = 5, 20000, 50
offset = [random.uniform(-MAX_SKEW_MS, MAX_SKEW_MS) * 1e6 for _ in range(N)]   # ns
drift = [random.uniform(-100, 100) * 1e-6 for _ in range(N)]                  # +-100 ppm
true_now = 0.0
T0 = 1e12                                                # the run starts at 1000 s: every clock positive
def phys(i): return lambda: int(true_now + (true_now - T0) * drift[i] + offset[i])
hlc, lamport = [HLC(phys(i)) for i in range(N)], [0] * N
queue, t = [], T0                                        # (true time, seq, kind, node, payload)
for k in range(MSGS):                                    # sends: about 5,000 a second, all nodes
    t += random.expovariate(1 / 200_000)
    heapq.heappush(queue, (t, k, "send", random.randrange(N), None))
bad = {"physical": 0, "lamport": 0, "hlc": 0}; ahead = []; max_c = 0; seq = MSGS
while queue:
    true_now, _, kind, node, msg = heapq.heappop(queue)
    if kind == "send":
        lamport[node] += 1
        payload = (phys(node)(), lamport[node], hlc[node].now())
        dest = random.choice([j for j in range(N) if j != node])
        seq += 1                                         # network delay 0.05-2 ms: messages overlap
        heapq.heappush(queue, (true_now + random.uniform(50_000, 2_000_000), seq, "recv", dest, payload))
    else:
        p_send, l_send, h_send = msg
        p_recv = phys(node)(); lamport[node] = max(lamport[node], l_send) + 1; h = hlc[node].update(h_send)
        bad["physical"] += p_recv <= p_send; bad["lamport"] += lamport[node] <= l_send; bad["hlc"] += h <= h_send
        ahead.append(h.l - p_recv); max_c = max(max_c, h.c)
def spread_at(t): v = [t + (t - T0) * d + o for d, o in zip(drift, offset)]; return (max(v) - min(v)) / 1e6
spread = max(spread_at(T0), spread_at(true_now))          # clocks move linearly: the extremes are at the ends
print(f"{N} nodes, clocks spread by up to {spread:.2f} ms, drift up to +-100 ppm, {MSGS} messages, {(true_now - T0) / 1e9:.1f} s")
for k, v in bad.items(): print(f"  {k:8} timestamps: receive not after send in {v:5d} of {MSGS} messages")
ahead.sort()
print(f"  HLC l minus the receiver's own clock: median {ahead[len(ahead) // 2] / 1e6:.2f} ms,"
      f" max {ahead[-1] / 1e6:.2f} ms (bound: the clock spread, {spread:.2f} ms)")
print(f"  HLC counter c reached at most {max_c}")
print(f"  Lamport clock reached {max(lamport)}, unrelated to time")
