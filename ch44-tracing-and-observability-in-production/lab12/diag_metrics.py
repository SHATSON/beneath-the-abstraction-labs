# diag_metrics.py - step 1, the symptom: request rate, p50 and p99 latency per service, per minute.
import json, urllib.parse, urllib.request
start, end = int(open("start").read()), int(open("end").read())
def at(expr, t):
    u = "http://127.0.0.1:9090/api/v1/query?" + urllib.parse.urlencode({"query": expr, "time": t})
    return {r["metric"].get("service", ""): float(r["value"][1])
            for r in json.load(urllib.request.urlopen(u))["data"]["result"]}
q = lambda p: f'histogram_quantile({p}, sum by (service, le) (rate(http_server_duration_seconds_bucket[1m])))'
print(f"{'minute':>6} {'req/s':>6} {'non-200/s':>9} | p50 ms  frontend orders inventory | p99 ms  frontend orders inventory")
for m in range(1, (end - start) // 60 + 1):
    t = start + 60 * m
    rate = at('sum by (service) (rate(http_server_duration_seconds_count{service="frontend"}[1m]))', t)
    bad = at('sum(rate(http_server_duration_seconds_count{status!="200"}[1m]))', t)
    p50, p99 = at(q(0.5), t), at(q(0.99), t)
    f = lambda d: "".join(f"{d.get(s, float('nan')) * 1000:9.1f}" for s in ("frontend", "orders", "inventory"))
    print(f"{m:6d} {rate.get('frontend', 0):6.1f} {bad.get('', 0):9.2f} |       {f(p50)} |       {f(p99)}")
