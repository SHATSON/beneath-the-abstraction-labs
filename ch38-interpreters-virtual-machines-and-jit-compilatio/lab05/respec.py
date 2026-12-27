# respec.py - Lab 5: watch one instruction specialise, fail its guard, and re-specialise
import dis

def add(a, b):
    return a + b

def show(when):
    op = [i for i in dis.get_instructions(add, adaptive=True) if i.opname.startswith("BINARY_OP")][0]
    print(f"{when:34} {op.opname}")

show("before any call")
for _ in range(1000): add(1, 2)
show("after 1000 calls with ints")
add(1.5, 2.5)
show("after 1 call with floats")
for n in (10, 100, 1000):
    for _ in range(n): add(1.5, 2.5)
    show(f"after {n} more calls with floats")
