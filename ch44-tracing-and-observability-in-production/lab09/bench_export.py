# bench_export.py - Simple vs Batch span processors when the exporter does real work (JSON to a file).
import json, time
from opentelemetry.sdk.trace import TracerProvider
from opentelemetry.sdk.trace.export import SimpleSpanProcessor, BatchSpanProcessor, SpanExporter, SpanExportResult
class JsonFile(SpanExporter):
    def __init__(self): self.f = open("/tmp/spans.jsonl", "w")
    def export(self, spans):
        for s in spans: self.f.write(s.to_json(indent=None) + "\n")
        self.f.flush(); return SpanExportResult.SUCCESS
for name, proc in (("Simple", SimpleSpanProcessor), ("Batch ", BatchSpanProcessor)):
    p = TracerProvider(); p.add_span_processor(proc(JsonFile()) if name == "Simple" else
                                               proc(JsonFile(), max_queue_size=100000))
    tr, n = p.get_tracer("b"), 20000
    t = time.perf_counter(); c = time.process_time()
    for _ in range(n):
        with tr.start_as_current_span("op", attributes={"http.route": "/item"}): pass
    caller = (time.perf_counter() - t) / n * 1e6
    p.shutdown()                                   # drain the queue: the export work still has to happen
    print(f"{name}: {caller:5.1f} us per span on the caller's thread, {(time.process_time() - c) / n * 1e6:5.1f} us per span of process CPU")
