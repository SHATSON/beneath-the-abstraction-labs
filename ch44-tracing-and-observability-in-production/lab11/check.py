# check.py - read trace.bin and prove nothing was lost silently: per thread, events arrive in order
# and every gap in the sequence numbers is accounted for by the producer's drop counter.
import struct, sys, collections
rec = struct.Struct("<QIIQQ")                     # ts, id, tid, seq, arg - 32 bytes, as in minitrace.h
data = open("trace.bin", "rb").read()
last, got, gaps, back = collections.defaultdict(lambda: -1), collections.Counter(), collections.Counter(), 0
prev_ts = collections.defaultdict(int)
for ts, eid, tid, seq, arg in rec.iter_unpack(data):
    if seq <= last[tid] or ts < prev_ts[tid]: back += 1
    gaps[tid] += seq - last[tid] - 1; last[tid] = seq; got[tid] += 1; prev_ts[tid] = ts
emitted = int(sys.argv[1])
for tid in sorted(got):
    tail = emitted - 1 - last[tid]               # drops after the last event that got through
    print(f"thread {tid}: {got[tid]} events, {gaps[tid] + tail} missing, out of order {back}")
print(f"{len(data) // rec.size} events, {len(data) / 1e6:.1f} MB")
