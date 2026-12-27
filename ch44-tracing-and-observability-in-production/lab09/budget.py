# budget.py - turn measured per-operation costs into an observability budget for two services.
COST_US = {                        # measured in this lab, this machine (best-of-three microbenchmarks)
    "ust_tracepoint_recording": 0.095, "ust_tracepoint_disabled": 0.0003,
    "otel_span_recorded": 17.6, "otel_span_10pct_sampled": 7.3,   # average over sampled and unsampled
    "otel_metric_op": 6.0, "json_log_line": 7.3, "log_below_level": 0.13,
}
BYTES = {"ust_event": 69e6 / 6e6}  # 69 MB of trace for 6,000,000 events
def report(name, req_us, rate, plan, budget):
    cost = sum(COST_US[op] * n for op, n in plan.items())
    share = cost / req_us
    print(f"{name}: {cost:6.2f} us of telemetry on a {req_us:.0f} us request = {share:6.2%} "
          f"(budget {budget:.0%}) -> {'within' if share <= budget else 'OVER'}")
    return share
print("== native C service, 20,000 requests/s per core, 50 us of CPU per request")
report("10 tracepoints recording", 50, 20000, {"ust_tracepoint_recording": 10}, 0.02)
report("10 tracepoints disabled ", 50, 20000, {"ust_tracepoint_disabled": 10}, 0.02)
print(f"  trace volume while recording: {10 * BYTES['ust_event'] * 20000 / 1e6:.1f} MB/s per core,"
      f" {10 * BYTES['ust_event'] * 20000 * 3600 / 1e9:.1f} GB per core-hour")
print("== Python service (shop.py), 675 us of CPU per request measured with the SDK disabled")
full = {"otel_span_recorded": 2, "otel_metric_op": 2, "json_log_line": 1}
report("2 spans, 2 metric ops, 1 log line, all sampled", 675, 1000, full, 0.05)
tuned = {"otel_span_recorded": 0.2, "otel_span_10pct_sampled": 2, "otel_metric_op": 2, "json_log_line": 1}
report("same, 10% of traces sampled                  ", 675, 1000, tuned, 0.05)
lean = {"otel_span_recorded": 0.2, "otel_span_10pct_sampled": 2, "otel_metric_op": 1, "log_below_level": 1}
report("10% sampled, 1 metric op, info logs off      ", 675, 1000, lean, 0.05)
