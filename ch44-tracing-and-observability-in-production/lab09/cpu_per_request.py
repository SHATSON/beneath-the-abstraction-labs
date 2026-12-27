# cpu_per_request.py - CPU time the shop service spends per request, with and without telemetry.
import os, subprocess, sys, time, urllib.request
def cpu(pid):                                          # user + system seconds of a process
    f = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split()
    return (int(f[11]) + int(f[12])) / os.sysconf("SC_CLK_TCK")
configs = (("SDK disabled          ", "shop.py", {"OTEL_SDK_DISABLED": "true"}),
           ("all spans, Simple     ", "shop.py", {}),
           ("10% sampled, Batch    ", "shop_tuned.py", {}))
for rep in range(2):
    for label, script, env in configs:
        p = subprocess.Popen([sys.executable, script, "8090"], env={**os.environ, **env},
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(2); c0 = cpu(p.pid); n = 2000
        for i in range(n): urllib.request.urlopen(f"http://127.0.0.1:8090/item/{i}").read()
        used = cpu(p.pid) - c0; p.terminate(); p.wait()
        print(f"run {rep}: {label} service CPU {used * 1e6 / n:5.0f} us per request")
