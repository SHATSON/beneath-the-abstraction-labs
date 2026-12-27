#!/usr/bin/env python3
# fold.py - convert bpftrace's map output of @[comm, kstack(perf), ustack(perf)] = count
# into "folded" stacks for flamegraph.pl:  comm;user frames (root first);kernel frames  count
import re, sys

def frames(block):
    out = []
    for line in block.strip().splitlines():
        line = line.strip()
        if not line:
            continue
        f = line.split(None, 1)[1] if ' ' in line else line      # drop the address column
        f = re.sub(r'\+\d+$', '', f.split(' (')[0])               # drop "+offset" and "(module)"
        out.append(f)
    return out[::-1]                                             # leaf first -> root first

text = sys.stdin.read()
for m in re.finditer(r'^@\[(.*?)\]: (\d+)$', text, re.S | re.M):
    body, n = m.group(1), m.group(2)
    comm, rest = body.split(',', 1)
    # rest = " <kernel stack lines>\n, <user stack lines>\n" ; an empty stack leaves just ","
    if rest.lstrip().startswith(','):                           # empty kernel stack: " , \n..."
        kstack, ustack = '', rest.lstrip()[1:]
    else:
        kstack, _, ustack = rest.partition('\n,')
    print(';'.join([comm.strip()] + frames(ustack) + frames(kstack)), n)
