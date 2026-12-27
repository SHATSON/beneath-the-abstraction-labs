# report.py - when did each alert fire and clear, relative to the injected faults? Plus a chart.
import json, urllib.parse, urllib.request
import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
t = [int(open(f"t{i}").read()) for i in range(5)]
def series(expr):
    u = "http://127.0.0.1:9090/api/v1/query_range?" + urllib.parse.urlencode(
        {"query": expr, "start": t[0], "end": t[4], "step": 1})
    return json.load(urllib.request.urlopen(u))["data"]["result"]
phase = lambda s: ["clean", "10% errors", "30% errors", "recovered"][sum(s >= x for x in t[1:4])]
for name in ("SLOSlowBurn", "SLOFastBurn"):
    r = series(f'ALERTS{{alertname="{name}",alertstate="firing"}}')
    ts = [int(float(v[0])) for v in r[0]["values"]] if r else []
    runs, start = [], None                        # contiguous firing intervals
    for a, b in zip([None] + ts, ts + [None]):
        if start is None: start = b
        elif b is None or b - a > 1: runs.append((start, a)); start = b
    for s, e in runs:
        print(f"{name}: fired at +{s - t[0]:3d} s ({phase(s)}, {s - t[sum(s >= x for x in t[1:4])]} s in),"
              f" cleared at +{e + 1 - t[0]:3d} s ({phase(e + 1)})")
    if not runs: print(f"{name}: never fired")
budget = series("slo:error_budget_remaining:ratio")[0]["values"][-1][1]
print(f"error budget remaining at the end (demo 30-day window = 12 h): {float(budget):.1%}")
fig, ax = plt.subplots(figsize=(9, 3.6))
for expr, label, color in (("slo:sli_error:ratio_rate5m", "5 s window (demo '5m')", "#9aa7b8"),
                           ("slo:sli_error:ratio_rate1h", "60 s window (demo '1h')", "#2a6fdb"),
                           ("slo:sli_error:ratio_rate6h", "360 s window (demo '6h')", "#e07b00")):
    v = series(expr)[0]["values"]
    ax.plot([float(x) - t[0] for x, _ in v], [float(y) for _, y in v], label=label, color=color, lw=2 if "5 s" not in label else 1)
for y, lab in ((0.144, "fast-burn threshold 14.4x"), (0.06, "slow-burn threshold 6x")):
    ax.axhline(y, color="#555", lw=1, ls="--"); ax.text(5, y + 0.006, lab, fontsize=8, color="#333")
for x in t[1:4]: ax.axvline(x - t[0], color="#bbb", lw=1)
for x, lab in zip(t[0:4], ["clean", "10% errors", "30% errors", "clean"]):
    ax.text(x - t[0] + 5, 0.42, lab, fontsize=8, color="#333")
ax.set_xlabel("seconds since start"); ax.set_ylabel("error ratio"); ax.set_ylim(0, 0.45)
ax.spines[["top", "right"]].set_visible(False); ax.legend(loc="upper left", bbox_to_anchor=(0.0, 0.85), fontsize=8, frameon=False)
fig.tight_layout(); fig.savefig("burn.png", dpi=150)
