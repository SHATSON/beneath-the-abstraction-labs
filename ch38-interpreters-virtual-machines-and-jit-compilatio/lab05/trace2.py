# trace2.py - Lab 5: what tracing costs CPython, at three levels of detail
import sys, time

def loop(count):
    i = 0
    s = 0
    while i < count:
        s = (s + i * i) % 1000003
        i = i + 1
    return s

def calls_only(frame, event, arg): return None          # sees the call, declines to trace inside it
def lines(frame, event, arg): return lines              # gets a 'line' event for every line executed
def opcodes(frame, event, arg):                         # gets an 'opcode' event for every instruction too
    frame.f_trace_opcodes = True
    return opcodes

for name, tracer in [("no tracer", None), ("call events only", calls_only), ("line events", lines), ("opcode events", opcodes)]:
    sys.settrace(tracer)
    t = time.perf_counter(); r = loop(1_000_000); t = time.perf_counter() - t
    sys.settrace(None)
    print(f"{name:18} {t * 1000:7.0f} ms   result {r}")
