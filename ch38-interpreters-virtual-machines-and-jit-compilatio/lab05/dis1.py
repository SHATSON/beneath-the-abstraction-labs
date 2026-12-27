# dis1.py - Lab 5: CPython's bytecode for Mini's benchmarks, before and after specialisation
import dis

def fib(n):
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)

def loop(count):
    i = 0
    s = 0
    while i < count:
        s = (s + i * i) % 1000003
        i = i + 1
    return s

print("== fib, as compiled")
dis.dis(fib)
print("== loop, as compiled")
dis.dis(loop)
fib(20); loop(1000)                     # warm up: let the interpreter specialise
print("== fib, after 21,891 calls")
dis.dis(fib, adaptive=True)
print("== loop, after 1,000 iterations")
dis.dis(loop, adaptive=True)
