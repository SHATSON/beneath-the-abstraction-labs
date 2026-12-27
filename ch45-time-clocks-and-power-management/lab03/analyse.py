# analyse.py - from truth.csv: how fast did chrony remove the 250 ms offset, and how well did it hold?
import csv, statistics
rows = [(float(r["elapsed_s"]), float(r["offset_ms"])) for r in csv.DictReader(open("truth.csv"))]
for limit in (100, 10, 1, 0.1):
    t = next((t for t, o in rows if abs(o) < limit and all(abs(o2) < limit for t2, o2 in rows if t2 >= t)), None)
    print(f"within {limit:>5} ms from t = {t:6.1f} s onwards")
tail = [o for t, o in rows if t >= 60]
print(f"after 60 s: mean {statistics.mean(tail) * 1000:+.1f} us, stdev {statistics.stdev(tail) * 1000:.1f} us,"
      f" worst {max(tail, key=abs) * 1000:+.1f} us ({len(tail)} samples)")
print("first 12 s:", " ".join(f"{o:.1f}" for t, o in rows[:13]))
