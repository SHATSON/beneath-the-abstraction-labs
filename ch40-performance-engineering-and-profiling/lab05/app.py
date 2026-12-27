# app.py - a small "report generator": parse CSV-like records, aggregate them, render a text report.
# Profiled in Lab 5 with perf and Python's perf trampolines (python3 -X perf).
import random, json, re

def make_records(n, seed=1):
    rng = random.Random(seed)
    cities = ["Lagos", "Lima", "Oslo", "Pune", "Kyiv", "Hanoi", "Quito", "Perth"]
    return [f"{i},{rng.choice(cities)},{rng.randint(1, 500)},{rng.random():.4f}" for i in range(n)]

LINE = re.compile(r"(\d+),(\w+),(\d+),([\d.]+)")

def parse(lines):
    out = []
    for line in lines:
        m = LINE.fullmatch(line)
        out.append({"id": int(m[1]), "city": m[2], "qty": int(m[3]), "price": float(m[4])})
    return out

def aggregate(rows):
    acc = {}
    for r in rows:
        a = acc.setdefault(r["city"], {"n": 0, "revenue": 0.0, "qtys": []})
        a["n"] += 1
        a["revenue"] += r["qty"] * r["price"]
        a["qtys"].append(r["qty"])
    for a in acc.values():
        q = sorted(a["qtys"])
        a["median_qty"] = q[len(q) // 2]
        del a["qtys"]
    return acc

def render(acc):
    lines = [f"{c:<8}{a['n']:>8}{a['revenue']:>14.2f}{a['median_qty']:>6}" for c, a in sorted(acc.items())]
    return "\n".join(lines) + "\n" + json.dumps(acc, sort_keys=True)

def main():
    for _ in range(3):
        lines = make_records(200_000)
        rows = parse(lines)
        report = render(aggregate(rows))
    print(report.splitlines()[0])

main()
