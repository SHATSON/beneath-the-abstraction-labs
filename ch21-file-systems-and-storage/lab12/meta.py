# meta.py - a metadata-heavy workload in one process: no fork/exec per file
import os, sys, time
M, dev, label = sys.argv[1], sys.argv[2], sys.argv[3]
N, DIRS = 5000, 20

def written():			# sectors written to the device so far
    return int(open(f"/sys/block/{dev}/stat").read().split()[6])

def phase(name, fn):
    s0, t0 = written(), time.perf_counter()
    fn()
    t1, s1 = time.perf_counter(), written()
    print(f" {name} {t1 - t0:6.2f}s {(s1 - s0) / 2048:6.1f}MiB |", end="", flush=True)

def create():
    for d in range(DIRS):
        os.mkdir(f"{M}/d{d}")
        for f in range(N // DIRS):
            fd = os.open(f"{M}/d{d}/f{f}", os.O_WRONLY | os.O_CREAT, 0o644)
            os.write(fd, b"x" * 100)
            os.close(fd)
    os.sync()

def fsync_create():
    os.mkdir(f"{M}/sync")
    for f in range(200):
        fd = os.open(f"{M}/sync/f{f}", os.O_WRONLY | os.O_CREAT, 0o644)
        os.write(fd, b"y" * 4096)
        os.fsync(fd)
        os.close(fd)

def stat_all():
    with open("/proc/sys/vm/drop_caches", "w") as f:
        f.write("3")
    n = 0
    for root, dirs, files in os.walk(M):
        for name in files:
            os.stat(os.path.join(root, name))
            n += 1
    assert n == N + 200, n

def rename_all():
    for d in range(DIRS):
        for f in range(N // DIRS):
            os.rename(f"{M}/d{d}/f{f}", f"{M}/d{(d + 1) % DIRS}/r{d}_{f}")
    os.sync()

def delete_all():
    for root, dirs, files in os.walk(M, topdown=False):
        for name in files:
            os.unlink(os.path.join(root, name))
        for name in dirs:
            os.rmdir(os.path.join(root, name))
    os.sync()

print(f"{label:6}", end="")
for name, fn in [("create", create), ("fsync200", fsync_create), ("stat", stat_all),
                 ("rename", rename_all), ("delete", delete_all)]:
    phase(name, fn)
print()
