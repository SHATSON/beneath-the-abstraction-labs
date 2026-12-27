# wakers.py - summarise wakeup.folded: for each blocked thread, who woke it and through what.
from collections import defaultdict
agg = defaultdict(float)
for l in open("wakeup.folded"):
    s, n = l.rsplit(" ", 1)
    fr = s.split(";")
    victim, waker = fr[0], fr[2]
    keep = [f for f in fr[3:] if f in ("holder", "waiter", "writer", "napper", "compute_ms",
                                         "__GI___lll_lock_wake", "hrtimer_wakeup", "mm_release",
                                         "ext4_end_io_end", "pv_native_safe_halt")]
    agg[(victim, waker, ";".join(keep))] += float(n)
for (victim, waker, via), us in sorted(agg.items(), key=lambda x: -x[1])[:8]:
    print(f"{us / 1000:7.1f} ms  {victim:<14} woken by {waker:<16} via {via}")
