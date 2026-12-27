# stats.py - Lab 1: summarise hyperfine JSON files: mean, standard deviation, coefficient of variation, spread
import json, statistics, sys
print(f"{'condition':34s} {'runs':>4s} {'mean':>8s} {'sd':>7s} {'CV':>6s} {'min':>8s} {'median':>8s} {'max':>8s}  (ms)")
for path in sys.argv[1:]:
    t = [x * 1000 for x in json.load(open(path))["results"][0]["times"]]
    m, sd = statistics.mean(t), statistics.stdev(t)
    print(f"{path.removesuffix('.json'):34s} {len(t):4d} {m:8.1f} {sd:7.2f} {100 * sd / m:5.1f}% {min(t):8.1f} {statistics.median(t):8.1f} {max(t):8.1f}")
