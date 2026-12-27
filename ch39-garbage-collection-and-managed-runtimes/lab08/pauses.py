# pauses.py - Lab 8: the stop-the-world pauses in each log, from -Xlog:safepoint
# A safepoint line ends with "Total: <ns> ns": the time all application threads were stopped.
import re, sys
for path in sys.argv[1:]:
    p = [int(m.group(1)) / 1e6 for line in open(path) if (m := re.search(r'Safepoint ".*Total: (\d+) ns', line))]
    gcs = len([l for l in open(path) if re.search(r'\[gc\s*\] GC\(\d+\) .*\d(ms|s)$', l)])
    p.sort()
    print(f"  {path.split('/')[-1][:-4]:11s} stops {len(p):4d}, total {sum(p):7.1f} ms, median {p[len(p)//2]:6.2f} ms, "
          f"p99 {p[int(len(p)*.99)]:6.2f} ms, max {p[-1]:6.2f} ms")
