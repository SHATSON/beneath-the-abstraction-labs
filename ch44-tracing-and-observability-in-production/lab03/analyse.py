# analyse.py - what ui.perfetto.dev shows, computed from the ftrace text:
# CPU time per task, wake-up latency per task, and a per-CPU timeline image.
import re, collections, sys
import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
ev = re.compile(r"\[(\d+)\]\s+\S+\s+([\d.]+): (\w+): (.*)")
running, since, cpu_time = {}, {}, collections.Counter()
wake_at, lat = {}, collections.defaultdict(list)
slices = []                                            # (cpu, start, end, comm)
t_first = None
for line in open("system.ftrace.txt"):
    m = ev.search(line)
    if not m: continue
    cpu, t, name, args = int(m[1]), float(m[2]), m[3], m[4]
    t_first = t_first if t_first is not None else t
    if name == "sched_wakeup":
        pid = int(re.search(r"pid=(\d+)", args)[1]); wake_at[pid] = t
    elif name == "sched_switch":
        f = dict(re.findall(r"(\w+)=(\S+)", args))
        prev, nxt = int(f["prev_pid"]), int(f["next_pid"])
        if cpu in running:
            comm, pid = running[cpu]
            if pid: cpu_time[comm] += t - since[cpu]; slices.append((cpu, since[cpu], t, comm))
        running[cpu], since[cpu] = (f["next_comm"], nxt), t
        if nxt in wake_at: lat[f["next_comm"]].append((t - wake_at.pop(nxt)) * 1e6)
span = t - t_first
print(f"trace span {span*1e3:.0f} ms on {len(since)} CPUs")
print("CPU time by task:")
for comm, s in cpu_time.most_common(6): print(f"  {comm:16} {s*1e3:8.1f} ms")
print("wake-up latency (wakeup -> running), by task:")
for comm, d in sorted(lat.items(), key=lambda kv: -len(kv[1]))[:5]:
    d.sort(); print(f"  {comm:16} n={len(d):3}  median {d[len(d)//2]:7.1f} us  max {d[-1]:7.1f} us")
top = [c for c, _ in cpu_time.most_common(4)]
colors = {c: plt.cm.tab10(i) for i, c in enumerate(top)}; colors["other"] = "0.7"
fig, ax = plt.subplots(figsize=(10, 2.4))
for cpu, a, b, comm in slices:
    ax.broken_barh([((a - t_first) * 1e3, (b - a) * 1e3)], (cpu - 0.4, 0.8),
                   color=colors.get(comm, colors["other"]))
ax.set_yticks(sorted(since)); ax.set_yticklabels([f"CPU {c}" for c in sorted(since)])
ax.set_xlabel("ms"); ax.legend(handles=[plt.Rectangle((0, 0), 1, 1, color=c) for c in colors.values()],
          labels=list(colors), loc="lower center", ncol=5, fontsize=8, bbox_to_anchor=(0.5, 1.0), frameon=False)
fig.tight_layout(); fig.savefig("timeline.png", dpi=120)
