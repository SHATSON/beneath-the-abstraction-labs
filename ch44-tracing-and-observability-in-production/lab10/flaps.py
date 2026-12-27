# flaps.py - how often would a single 5 s window over the fast-burn threshold have paged in the 10% phase?
import json, urllib.parse, urllib.request
t = [int(open(f"t{i}").read()) for i in range(5)]
u = "http://127.0.0.1:9090/api/v1/query_range?" + urllib.parse.urlencode(
    {"query": "slo:sli_error:ratio_rate5m > 0.144", "start": t[1], "end": t[2] - 1, "step": 1})
r = json.load(urllib.request.urlopen(u))["data"]["result"]
ts = [int(float(v[0])) for v in r[0]["values"]] if r else []
starts = sum(1 for a, b in zip([None] + ts, ts) if a is None or b - a > 1)
print(f"5 s window above 14.4x for {len(ts)} of {t[2] - t[1]} s of the 10% phase, in {starts} separate episodes")
