# plot.py - the true offset (from truth.csv) and chrony's frequency estimate (from its tracking log).
import csv, datetime
import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
rows = [(float(r["elapsed_s"]), float(r["offset_ms"])) for r in csv.DictReader(open("truth.csv"))]
trk = [l.split() for l in open("log/tracking.log") if l[:2] == "20"]
t0 = datetime.datetime.fromisoformat(trk[0][0] + " " + trk[0][1])
tf = [((datetime.datetime.fromisoformat(r[0] + " " + r[1]) - t0).total_seconds(), -float(r[4])) for r in trk[3:]]
fig, (a, b) = plt.subplots(1, 2, figsize=(10, 3.4))
a.semilogy([t for t, o in rows], [max(abs(o), 1e-3) for t, o in rows], color="#2a6fdb", lw=1.5)
a.set_xlabel("seconds since chronyd started"); a.set_ylabel("|true offset| (ms, log scale)")
a.set_title("System clock vs reference", fontsize=10)
b.plot([t for t, f in tf], [f for t, f in tf], color="#e07b00", lw=1.2)
b.axhline(40, color="#555", ls="--", lw=1); b.text(150, 41.5, "true error: 40 ppm", fontsize=8)
b.set_ylim(20, 50); b.set_xlabel("seconds since chronyd started"); b.set_ylabel("ppm")
b.set_title("chrony's estimate of the clock's frequency error", fontsize=10)
for ax in (a, b): ax.spines[["top", "right"]].set_visible(False)
fig.tight_layout(); fig.savefig("discipline.png", dpi=150)
