# dashboard.py - render a four-panel dashboard from Prometheus range queries (what Grafana would draw).
import json, urllib.parse, urllib.request
import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
t = [int(open(f"t{i}").read()) for i in range(4)]
def rng(expr):
    url = "http://127.0.0.1:9090/api/v1/query_range?" + urllib.parse.urlencode(
        {"query": expr, "start": t[0], "end": t[3], "step": 5})
    r = json.load(urllib.request.urlopen(url))["data"]["result"]
    return ([(float(x) - t[0]) for x, _ in r[0]["values"]], [float(v) for _, v in r[0]["values"]]) if r else ([], [])
H = 'sum by (le) (rate(http_request_duration_seconds_bucket[1m]))'
panels = [
  ("Requests per second", [("all", 'sum(rate(http_requests_total[1m]))')], 1),
  ("Error ratio", [("non-200 / all", 'sum(rate(http_requests_total{http_response_status_code!="200"}[1m])) / sum(rate(http_requests_total[1m]))')], 1),
  ("Latency (ms)", [(f"p{q}", f'histogram_quantile(0.{q}, {H})') for q in (50, 90, 99)], 1000),
  ("Node CPU busy", [("all CPUs", '1 - avg(rate(node_cpu_seconds_total{mode="idle"}[1m]))')], 1),
]
fig, axes = plt.subplots(2, 2, figsize=(11, 5.5))
for ax, (title, series, scale) in zip(axes.flat, panels):
    for label, expr in series:
        x, y = rng(expr); ax.plot(x, [v * scale for v in y], label=label)
    for edge in (t[1] - t[0], t[2] - t[0]): ax.axvline(edge, color="0.6", ls="--", lw=0.8)
    ax.set_title(title, fontsize=10, pad=12); ax.set_xlabel("s"); ax.legend(fontsize=8)
for ax in axes.flat:
    for x, name in ((40, "normal"), (120, "slow db"), (200, "errors")):
        ax.text(x, 1.01, name, transform=ax.get_xaxis_transform(), ha="center", fontsize=7, color="0.4")
fig.tight_layout(); fig.savefig("dashboard.png", dpi=110)
