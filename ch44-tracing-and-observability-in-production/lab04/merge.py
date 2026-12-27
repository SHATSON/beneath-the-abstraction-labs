# merge.py - put LTTng user-space events and perf kernel events on one CLOCK_MONOTONIC timeline,
# then explain each request: time on CPU, time off CPU, and what the kernel was doing meanwhile.
import re, subprocess
PERF = "/usr/lib/linux-tools/6.8.0-155-generic/perf"
ev = []                                                    # (ns, source, text)
for line in subprocess.run(["babeltrace2", "--clock-cycles", "ust"], capture_output=True, text=True).stdout.splitlines():
    ns = int(re.match(r"\[(\d+)\]", line)[1]); name = re.search(r"app:(\w+)", line)[1]
    f = dict(re.findall(r"(\w+) = \"?([^,\"}]+)\"?", line.split("}, {")[-1]))
    tid = int(re.search(r"vtid = (\d+)", line)[1])
    ev.append((ns, "user", name, f, tid))
out = subprocess.run([PERF, "script", "-i", "kernel.data", "-F", "tid,time,event,trace", "--ns"],
                     capture_output=True, text=True).stdout
for line in out.splitlines():
    m = re.match(r"\s*(\d+)\s+([\d.]+):\s+(\S+):\s+(.*)", line)
    if not m: continue
    s, frac = m[2].split("."); ns = int(s) * 10**9 + int(frac.ljust(9, "0"))
    ev.append((ns, "kernel", m[3], m[4], int(m[1])))
ev.sort()
tid = next(e[4] for e in ev if e[1] == "user")
print(f"app thread {tid}: {sum(e[1] == 'user' for e in ev)} user events, "
      f"{sum(e[1] == 'kernel' for e in ev)} kernel events in the window\n")
t0 = None; req = None; oncpu_since = None
for ns, src, name, f, etid in ev:
    if src == "user" and name == "request_start":
        req = dict(id=f["id"], route=f["route"], start=ns, off=0, why=[]); t0 = t0 or ns; oncpu_since = ns; off_since = None
    if req is None: continue
    if src == "kernel" and name == "sched:sched_switch" and re.match(rf"\S+:{tid} ", f):
        off_since = ns                                        # our thread left the CPU
    elif src == "kernel" and name == "sched:sched_switch" and f" ==> " in f and f.split(" ==> ")[1].startswith(f"app:{tid} "):
        if off_since: req["off"] += ns - off_since; off_since = None
    elif src == "kernel" and etid == tid and "syscalls" in name:
        req["why"].append(name.split(":")[1])
    elif src == "kernel" and name.startswith("block:block_rq_issue") and etid == tid:
        req["why"].append("block_rq_issue")
    if src == "user" and name == "request_end":
        total = (ns - req["start"]) / 1e3
        print(f"t={(req['start']-t0)/1e6:7.3f} ms  request {req['id']} {req['route']:9} total {total:8.1f} us, "
              f"off CPU {req['off']/1e3:8.1f} us  kernel: {' '.join(dict.fromkeys(req['why'])) or '-'}")
        req = None

# the merged timeline of request 2, as one would see it in a trace viewer
s = next(e[0] for e in ev if e[1] == "user" and e[2] == "request_start" and e[3]["id"] == "2")
e_ = next(e[0] for e in ev if e[1] == "user" and e[2] == "request_end" and e[3]["id"] == "2")
print("\nrequest 2, merged:")
for ns, src, name, f, etid in ev:
    if s <= ns <= e_ and (etid == tid or "block" in name or (src == "kernel" and f"app:{tid}" in f)):
        text = f"{f['route'] if 'route' in f else ''}" if src == "user" else f[:70]
        print(f"  +{(ns - s)/1e3:7.1f} us  {src:6} {name:32} {text}")
