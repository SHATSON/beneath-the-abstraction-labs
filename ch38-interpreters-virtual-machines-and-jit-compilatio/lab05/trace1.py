# trace1.py - Lab 5: count the bytecode instructions CPython executes, with sys.settrace
import collections, dis, sys

def loop(count):
    i = 0
    s = 0
    while i < count:
        s = (s + i * i) % 1000003
        i = i + 1
    return s

counts = collections.Counter()
def tracer(frame, event, arg):
    if frame.f_code is not loop.__code__:
        return None                          # do not trace other functions
    frame.f_trace_opcodes = True             # ask for an 'opcode' event before every instruction
    if event == "opcode":
        counts[dis.opname[frame.f_code.co_code[frame.f_lasti]]] += 1
    return tracer

sys.settrace(tracer)
loop(1000)
sys.settrace(None)
total = sum(counts.values())
print(f"{total} instructions for 1000 iterations")
for name, n in counts.most_common():
    print(f"  {name:22} {n}")
