# waterfall.py - assemble spans from all services into traces and draw the slowest as a waterfall.
import json, collections
import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
spans = [json.loads(l) for l in open("spans.jsonl")]
traces = collections.defaultdict(list)
for s in spans: traces[s["trace_id"]].append(s)
def dur(s): return (s["end_ns"] - s["start_ns"]) / 1e6
roots = {t: next(s for s in ss if s["parent"] is None) for t, ss in traces.items()}
print(f"{len(spans)} spans, {len(traces)} traces, services: {sorted({s['service'] for s in spans})}")
print("traces by duration (ms):", sorted(round(dur(r), 1) for r in roots.values()))
tid = max(roots, key=lambda t: dur(roots[t])); ss = traces[tid]; t0 = roots[tid]["start_ns"]
rows = []
def walk(parent, depth):
    for s in sorted((x for x in ss if x["parent"] == parent), key=lambda x: x["start_ns"]):
        rows.append((depth, s)); walk(s["span_id"], depth + 1)
walk(None, 0)
print(f"\nslowest trace {tid}:")
for depth, s in rows:
    print(f"  {s['service']:10} {'  ' * depth}{s['name']:24} start +{(s['start_ns'] - t0) / 1e6:6.2f}  {dur(s):6.2f} ms")
colors = {"frontend": "tab:blue", "orders": "tab:orange", "inventory": "tab:green"}
fig, ax = plt.subplots(figsize=(10, 3.2))
for i, (depth, s) in enumerate(rows):
    ax.barh(i, dur(s), left=(s["start_ns"] - t0) / 1e6, color=colors[s["service"]])
    ax.text((s["end_ns"] - t0) / 1e6 + 1, i, f"{s['service']}: {s['name']}  {dur(s):.1f} ms", va="center", fontsize=7)
ax.set_yticks([]); ax.invert_yaxis(); ax.set_xlabel("ms since the trace started")
ax.set_xlim(0, dur(roots[tid]) * 1.6); ax.set_title(f"trace {tid[:16]}...", fontsize=9)
fig.tight_layout(); fig.savefig("waterfall.png", dpi=120)
