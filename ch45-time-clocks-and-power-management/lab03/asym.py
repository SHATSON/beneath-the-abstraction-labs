# asym.py - with the reference set to the system clock itself (offset 0, 0 ppm), measure each half of
# the NTP exchange directly: request path (T2 - T1) and reply path (T4 - T3), and the offset NTP computes.
import socket, statistics, struct, time
def ntp2unix(q): return (q >> 32) - 2208988800 + (q & 0xffffffff) / 2**32
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.settimeout(1)
up, down, off = [], [], []
for i in range(400):
    t1 = time.time()
    s.sendto(bytes(40) + struct.pack("!Q", int((t1 + 2208988800) * 2**32)), ("127.0.0.1", 12300))
    data = s.recv(512); t4 = time.time()
    t2, t3 = (ntp2unix(q) for q in struct.unpack("!QQ", data[32:48]))
    up.append((t2 - t1) * 1e6); down.append((t4 - t3) * 1e6); off.append(((t2 - t1) + (t3 - t4)) / 2 * 1e6)
    time.sleep(0.005)
print(f"request path T2-T1: median {statistics.median(up):6.1f} us")
print(f"reply path   T4-T3: median {statistics.median(down):6.1f} us")
print(f"NTP offset estimate ((T2-T1)+(T3-T4))/2: median {statistics.median(off):+6.1f} us (true offset: 0)")
