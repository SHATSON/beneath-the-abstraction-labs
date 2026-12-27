# bench_py.py - per-operation cost of OpenTelemetry spans and metrics, and of a JSON log line, in Python.
import io, json, logging, time
from opentelemetry import trace, metrics
from opentelemetry.sdk.trace import TracerProvider
from opentelemetry.sdk.trace.export import SimpleSpanProcessor, BatchSpanProcessor, SpanExporter, SpanExportResult
from opentelemetry.sdk.trace.sampling import TraceIdRatioBased
from opentelemetry.sdk.metrics import MeterProvider
from opentelemetry.sdk.metrics.export import InMemoryMetricReader

class Discard(SpanExporter):                           # export cost excluded: measure the SDK itself
    def export(self, spans): return SpanExportResult.SUCCESS

def per_op(fn, n=50000):
    best = 1e9
    for _ in range(3):
        t = time.perf_counter()
        for _ in range(n): fn()
        best = min(best, (time.perf_counter() - t) / n)
    return best * 1e6                                   # microseconds

def span_cost(provider):
    tr = provider.get_tracer("bench") if provider else trace.NoOpTracer()
    def op():
        with tr.start_as_current_span("op", attributes={"http.route": "/item"}): pass
    return per_op(op)

def batch():
    p = TracerProvider(); p.add_span_processor(BatchSpanProcessor(Discard(), max_queue_size=100000)); return p
def simple():
    p = TracerProvider(); p.add_span_processor(SimpleSpanProcessor(Discard())); return p
def sampled10():
    p = TracerProvider(sampler=TraceIdRatioBased(0.1)); p.add_span_processor(BatchSpanProcessor(Discard(), max_queue_size=100000)); return p

print(f"empty function call            {per_op(lambda: None):6.2f} us")
print(f"span, no-op tracer (API only)  {span_cost(None):6.2f} us")
print(f"span, SDK + SimpleSpanProcessor{span_cost(simple()):6.2f} us")
print(f"span, SDK + BatchSpanProcessor {span_cost(batch()):6.2f} us")
print(f"span, SDK, 10% sampled (batch) {span_cost(sampled10()):6.2f} us")
m = MeterProvider(metric_readers=[InMemoryMetricReader()]).get_meter("bench")
c, h = m.create_counter("c"), m.create_histogram("h")
attrs = {"http.route": "/item", "http.response.status_code": 200}
print(f"counter.add with 2 attributes  {per_op(lambda: c.add(1, attrs)):6.2f} us")
print(f"histogram.record, 2 attributes {per_op(lambda: h.record(0.012, attrs)):6.2f} us")
log = logging.getLogger("bench"); log.propagate = False
handler = logging.StreamHandler(io.StringIO())
handler.setFormatter(logging.Formatter("%(message)s")); log.addHandler(handler); log.setLevel(logging.INFO)
print(f"JSON log line (to memory)      {per_op(lambda: log.info(json.dumps({'msg': 'request', 'status': 200, 'latency_ms': 12.5}))):6.2f} us")
log.setLevel(logging.WARNING)
print(f"log call below level (dropped) {per_op(lambda: log.info('request %s', 200)):6.2f} us")
