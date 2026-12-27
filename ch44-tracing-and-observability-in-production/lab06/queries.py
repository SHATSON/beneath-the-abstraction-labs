# queries.py - ask Prometheus the questions a dashboard asks, at the end of each phase.
import json, sys, urllib.parse, urllib.request
Q = {
  "request rate (req/s)":  'sum(rate(http_requests_total[1m]))',
  "error ratio":           'sum(rate(http_requests_total{http_response_status_code!="200"}[1m])) / sum(rate(http_requests_total[1m]))',
  "p50 latency (s)":       'histogram_quantile(0.5, sum by (le) (rate(http_request_duration_seconds_bucket[1m])))',
  "p90 latency (s)":       'histogram_quantile(0.9, sum by (le) (rate(http_request_duration_seconds_bucket[1m])))',
  "p99 latency (s)":       'histogram_quantile(0.99, sum by (le) (rate(http_request_duration_seconds_bucket[1m])))',
  "node CPU busy":         '1 - avg(rate(node_cpu_seconds_total{mode="idle"}[1m]))',
}
def q(expr, t):
    url = "http://127.0.0.1:9090/api/v1/query?" + urllib.parse.urlencode({"query": expr, "time": t})
    r = json.load(urllib.request.urlopen(url))["data"]["result"]
    return float(r[0]["value"][1]) if r else float("nan")
t = [int(open(f"t{i}").read()) for i in range(4)]
print(f"{'':24}{'normal':>10}{'slow db':>10}{'errors':>10}")
for name, expr in Q.items():
    print(f"{name:24}" + "".join(f"{q(expr, t[i + 1] - 5):10.4f}" for i in range(3)))
