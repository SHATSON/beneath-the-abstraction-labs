# model.py - what the latency distribution must be if requests arrive at a steady rate and the
# server stalls for S ms out of every P ms.  A request that lands t ms into a stall waits S - t.
S, P = 500.0, 5000.0
f = S / P                                     # fraction of requests that land inside a stall
for q in (0.90, 0.95, 0.99, 0.999):
    tail = 1 - q                              # P(wait > x) = f * (S - x) / S  =>  x = S * (1 - tail / f)
    x = S * (1 - tail / f) if tail < f else 0.0
    print(f"p{q * 100:g}: {x:6.1f} ms")
print(f"mean added wait: {f * S / 2:.1f} ms")
