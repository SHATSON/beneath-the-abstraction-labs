# Chapter 44: Tracing and Observability in Production

Source files for the labs in chapter 44 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab02 — Lab 2: Static tracepoints in a user-space program with LTTng-UST (Foundation)

- `lab02/app.c`
- `lab02/app_tp.c`
- `lab02/app_tp.h`

## lab03 — Lab 3: A system-wide scheduling trace for Perfetto (Foundation)

- `lab03/analyse.py`
- `lab03/record.sh`
- `lab03/workload.sh`

## lab04 — Lab 4: Correlating user-space and kernel events on one clock (Core)

- `lab04/app.c`
- `lab04/merge.py`
- `lab04/record.sh`

## lab05 — Lab 5: Instrumenting a service with OpenTelemetry (Foundation)

- `lab05/slow.py`

## lab06 — Lab 6: Scraping metrics with Prometheus and building a dashboard (Core)

- `lab06/dashboard.py`
- `lab06/phases.sh`
- `lab06/prometheus.yml`
- `lab06/queries.py`

## lab07 — Lab 7: Propagating trace context across three services (Core)

- `lab07/waterfall.py`

## lab09 — Lab 9: Measuring tracing overhead and setting a budget (Core)

- `lab09/bench_export.py`
- `lab09/bench_py.py`
- `lab09/bench_ust.c`
- `lab09/budget.py`
- `lab09/cpu_per_request.py`
- `lab09/run_native.sh`

## lab10 — Lab 10: Alerting on SLOs and error budgets (Challenge)

- `lab10/flaps.py`
- `lab10/gen_rules.py`
- `lab10/phases.sh`
- `lab10/prometheus.yml`
- `lab10/report.py`
- `lab10/slo.test.yml`

## lab11 — Lab 11: A mini tracer with lock-free ring buffers (Challenge)

- `lab11/check.py`
- `lab11/minitrace.c`
- `lab11/minitrace.h`
- `lab11/run.sh`

## lab12 — Lab 12: Diagnosing an incident from telemetry alone (Challenge)

- `lab12/diag_logs.sh`
- `lab12/diag_metrics.py`
- `lab12/diag_traces.py`
- `lab12/prometheus.yml`
- `lab12/run.sh`
- `lab12/sealed/incident.sh`
