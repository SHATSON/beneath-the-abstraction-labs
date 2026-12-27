# diag_traces.py - step 2, where the time goes: inside inventory's server span, how much is the
# database query (its child span) and how much is spent before the query starts?
import json, collections, statistics
start, end = (int(open(f).read()) * 10**9 for f in ("start", "end"))
spans = [json.loads(l) for l in open("spans.jsonl")]
by_id = {s["span_id"]: s for s in spans}
rows = collections.defaultdict(lambda: {"server": [], "query": [], "before": []})
for s in spans:
    if s["name"] == "SELECT stock" and s["parent"] in by_id and s["start_ns"] < end:
        p = by_id[s["parent"]]                       # inventory's server span for this request
        m = (p["start_ns"] - start) // 60_000_000_000 + 1
        if m > (end - start) // 60_000_000_000: continue   # the last, partial minute
        rows[m]["server"].append((p["end_ns"] - p["start_ns"]) / 1e6)
        rows[m]["query"].append((s["end_ns"] - s["start_ns"]) / 1e6)
        rows[m]["before"].append((s["start_ns"] - p["start_ns"]) / 1e6)
print("minute  requests | median ms: server  query  before-query | p99 ms: server  query  before-query")
for m in sorted(rows):
    r = rows[m]; p99 = lambda v: statistics.quantiles(v, n=100)[98]
    print(f"{m:6d} {len(r['server']):9d} |        {statistics.median(r['server']):7.1f} {statistics.median(r['query']):6.1f}"
          f" {statistics.median(r['before']):13.1f} |     {p99(r['server']):7.1f} {p99(r['query']):6.1f} {p99(r['before']):13.1f}")
