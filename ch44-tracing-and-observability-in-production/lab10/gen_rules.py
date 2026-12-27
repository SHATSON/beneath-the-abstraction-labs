# gen_rules.py - write multi-window, multi-burn-rate SLO rules for the shop's availability SLO.
# slo.rules.yml uses real windows; slo-demo.rules.yml divides every window by 60 for a live demo.
SLO, PERIOD = 0.99, "30d"                         # 99% of requests succeed, over 30 days
WINDOWS = ["5m", "30m", "1h", "6h", PERIOD]
SECONDS = {"m": 60, "h": 3600, "d": 86400}
def scaled(w, k): return f"{int(w[:-1]) * SECONDS[w[-1]] // k}s" if k > 1 else w
def rules(k):
    budget = 1 - SLO
    out = ["groups:", "  - name: shop-slo", "    rules:"]
    for w in WINDOWS:                             # recording rules: the error ratio over each window
        out += [f"      - record: slo:sli_error:ratio_rate{w}",
                f"        expr: >-",
                f"          (sum(rate(http_requests_total{{job=\"shop\",http_response_status_code=~\"5..\"}}[{scaled(w, k)}])) or vector(0))",
                f"          / sum(rate(http_requests_total{{job=\"shop\"}}[{scaled(w, k)}]))"]
    out += [f"      - record: slo:error_budget_remaining:ratio",
            f"        expr: 1 - slo:sli_error:ratio_rate{PERIOD} / {budget:g}"]
    for name, rate, long, short, sev, spent in (("SLOFastBurn", 14.4, "1h", "5m", "page", "2%"),
                                                ("SLOSlowBurn", 6, "6h", "30m", "page", "5%")):
        out += [f"      - alert: {name}",
                f"        expr: >-",
                f"          slo:sli_error:ratio_rate{long} > {rate} * {budget:g}",
                f"          and slo:sli_error:ratio_rate{short} > {rate} * {budget:g}",
                f"        labels: {{severity: {sev}}}",
                f"        annotations: {{summary: \"burning error budget at over {rate}x: {spent} of it gone in {long}\"}}"]
    return "\n".join(out) + "\n"
open("slo.rules.yml", "w").write(rules(1))
open("slo-demo.rules.yml", "w").write(rules(60))
