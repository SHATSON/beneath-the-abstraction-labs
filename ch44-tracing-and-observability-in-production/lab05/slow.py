# slow.py - read spans.jsonl, print each trace slower than 50 ms as an indented tree.
import json, collections
spans = [json.loads(l) for l in open("spans.jsonl")]
by_trace = collections.defaultdict(list)
for s in spans: by_trace[s["trace_id"]].append(s)
def tree(ss, parent=None, depth=0, t0=None):
    for s in sorted((x for x in ss if x["parent"] == parent), key=lambda x: x["start_ns"]):
        t0 = t0 or s["start_ns"]
        print(f"  {'  ' * depth}{s['name']:14} +{(s['start_ns'] - t0) / 1e6:6.2f} ms  "
              f"{(s['end_ns'] - s['start_ns']) / 1e6:6.2f} ms  {s['status']}  {s['attrs']}")
        tree(ss, s["span_id"], depth + 1, t0)
roots = [s for s in spans if s["parent"] is None]
print(f"{len(spans)} spans in {len(by_trace)} traces")
for r in roots:
    if (r["end_ns"] - r["start_ns"]) > 50e6 or r["status"] == "ERROR":
        print(f"trace {r['trace_id']}:"); tree(by_trace[r["trace_id"]])
