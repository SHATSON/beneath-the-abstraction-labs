# rta.py - rate-monotonic analysis: utilisation, the Liu-Layland bound and exact response times.
import math, sys
def analyse(name, tasks):                   # tasks: (C, T), deadline = period
    tasks = sorted(tasks, key=lambda t: t[1])         # rate-monotonic: shorter period = higher priority
    n = len(tasks); U = sum(c / t for c, t in tasks); bound = n * (2 ** (1 / n) - 1)
    print(f"{name}: U = {U:.3f}, Liu-Layland bound for n={n} is {bound:.3f}"
          f" -> {'schedulable' if U <= bound else 'test inconclusive'}")
    for i, (c, t) in enumerate(tasks):
        r = c + sum(cj for cj, _ in tasks[:i])
        while True:                                     # R = C_i + sum over higher j of ceil(R/T_j) C_j
            nr = c + sum(math.ceil(r / tj) * cj for cj, tj in tasks[:i])
            if nr == r or nr > t: r = nr; break
            r = nr
        print(f"  task C={c} T={t}: worst-case response {r} -> {'meets' if r <= t else 'MISSES'} deadline {t}")
analyse("set A", [(1, 4), (2, 6), (3, 12)])
analyse("set B", [(1, 4), (2, 6), (4, 10)])
