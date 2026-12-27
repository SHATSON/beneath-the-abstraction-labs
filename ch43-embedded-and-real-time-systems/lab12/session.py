# session.py - run the node in QEMU, change the temperature, attempt a corrupted update,
# then a good one, and show what the bootloader and application print.
import os, socket, struct, subprocess, sys, time
for f in ("uart.sock", "mon.sock"):
    if os.path.exists(f): os.remove(f)
qemu = subprocess.Popen(["qemu-system-arm", "-M", "mps2-an385", "-display", "none", "-icount", "shift=5",
    "-kernel", "boot.elf", "-device", "loader,file=app_v1.img,addr=0x4000,force-raw=on",
    "-device", "tmp105,bus=i2c,address=0x48,id=sensor",
    "-chardev", "socket,id=u,path=uart.sock,server=on,wait=on", "-serial", "chardev:u",
    "-monitor", "unix:mon.sock,server,nowait"], stderr=subprocess.DEVNULL)
while not os.path.exists("uart.sock"): time.sleep(0.05)   # QEMU waits for this connection
uart = socket.socket(socket.AF_UNIX); uart.connect("uart.sock"); uart.settimeout(0.05)
time.sleep(0.2)
def mon(cmd):
    s = socket.socket(socket.AF_UNIX); s.connect("mon.sock"); s.sendall((cmd + "\n").encode()); time.sleep(0.2); s.close()
def show(seconds):
    end, buf = time.time() + seconds, b""
    while time.time() < end:
        try: buf += uart.recv(4096)
        except socket.timeout: pass
    sys.stdout.write(buf.decode(errors="replace"))
def send_update(img, corrupt=False):
    hdr, body = img[:16], bytearray(img[0x100:])
    if corrupt: body[200] ^= 0x01                    # one bit flipped in transit
    uart.sendall(b"u"); show(0.6)                    # wait for "update: ready"
    uart.sendall(hdr + bytes(body))
show(0.5)
print("### host: setting the sensor to 23.5 C"); mon("qom-set sensor temperature 23500"); show(0.35)
v2 = open("app_v2.img", "rb").read()
print("### host: sending v2 with one bit flipped"); send_update(v2, corrupt=True); show(0.4)
print("### host: sending v2 intact"); send_update(v2); show(1.0)
qemu.kill()
