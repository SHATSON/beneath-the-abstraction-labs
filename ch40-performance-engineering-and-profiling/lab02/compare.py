# compare.py - Lab 2: is command B really faster than command A?  For each pair of commands in a hyperfine
# JSON file: the ratio of medians with a 95% bootstrap confidence interval, and a Mann-Whitney U test, which
# assumes nothing about the shape of the distributions (benchmark times are rarely normal)
import json, random, statistics, sys
from scipy.stats import mannwhitneyu

def boot_ratio(a, b, n=10000, rng=random.Random(1)):
    rs = sorted(statistics.median(rng.choices(b, k=len(b))) / statistics.median(rng.choices(a, k=len(a))) for _ in range(n))
    return rs[int(0.025 * n)], rs[int(0.975 * n)]

res = json.load(open(sys.argv[1]))["results"]
t = {r["command"]: [x * 1000 for x in r["times"]] for r in res}
names = list(t)
for i, a in enumerate(names):
    for b in names[i + 1:]:
        ratio = statistics.median(t[b]) / statistics.median(t[a])
        lo, hi = boot_ratio(t[a], t[b])
        p = mannwhitneyu(t[a], t[b]).pvalue
        print(f"{b[:40]:40s} / {a[:40]:40s}: median ratio {ratio:5.3f}, 95% CI [{lo:.3f}, {hi:.3f}], Mann-Whitney p = {p:.2g}")
