#!/bin/sh
# test.sh - build minidock, prepare an image and a bridge, then exercise every feature.
gcc -O2 -Wall -o minidock minidock.c -lseccomp || exit 1
D=/var/lib/minidock; rm -rf $D; mkdir -p $D/layers
python3 /lab/lab09/mkimage.py /srv/images/busybox $D/img v1 > /dev/null
L=$(python3 /lab/lab12/unpack.py $D/img v1 $D/layers) || exit 1
echo "### image unpacked into lower dirs: $L"
echo "  image config: $(cat $D/layers/last-config.json)"
ip link add br0 type bridge; ip addr add 10.31.0.1/24 dev br0; ip link set br0 up
sysctl -qw net.ipv4.ip_forward=1
echo "### 1. the image's own command"
./minidock -n web1 -l $L /app/hello.sh; echo "  exit: $?"
echo "### 2. what the process inside has, and hasn't"
./minidock -n probe -l $L sh -c '
  grep -E "^(CapEff|CapBnd|NoNewPrivs|Seccomp):" /proc/self/status | tr "\t" " " | sed "s/^/  /"
  echo "  cgroup: $(cat /proc/self/cgroup)   hostname: $(hostname)   pid: $$"
  mount -t tmpfs t /mnt 2>&1 | head -1 | sed "s/^/  /"
  unshare -n true 2>&1 | sed "s/^/  /"
  ls /etc | tr "\n" " " | sed "s/^/  \/etc: /"; echo
  echo "written inside" > /etc/new-file'
echo "  the write is in the upper layer: $(ls $D/c/probe/upper/etc)"
echo "### 3. limits: 32 MiB of memory, then at most 10 processes"
./minidock -n mem -l $L -m 32M sh -c 'x=$(head -c 100000000 /dev/zero | tr "\0" a); echo "  allocated ${#x} bytes"'; echo "  exit: $?"
./minidock -n forks -l $L -p 10 sh -c 'for i in 1 2 3 4 5 6 7 8 9 10 11 12; do sleep 5 & done 2>&1 | head -1 | sed "s/^/  /"; echo "  processes: $(ps | wc -l)"'
echo "### 4. networking: a web server container and a client container"
./minidock -n web -l $L -i 10.31.0.10 sh -c 'mkdir -p /www && echo "hello from container web ($(hostname))" > /www/index.html && httpd -f -p 80 -h /www' &
sleep 3
./minidock -n client -l $L -i 10.31.0.11 sh -c 'ip addr show eth0 | grep -o "inet [0-9./]*" | sed "s/^/  client eth0: /"; wget -qO- http://10.31.0.10/ | sed "s/^/  client got: /"'
echo "  host bridge ports: $(bridge link | awk '{print $2}' | tr '\n' ' ')"
pkill -TERM -x httpd; wait
echo "### 5. start-up cost: 10 runs of 'true', minidock versus runc (emulated machine)"
umoci unpack --image $D/img:v1 $D/bundle > /dev/null
python3 -c "import json; f='$D/bundle/config.json'; c=json.load(open(f)); c['process']['terminal']=False; c['process']['args']=['true']; json.dump(c,open(f,'w'))"
t0=$(cut -d' ' -f1 /proc/uptime)
for i in 1 2 3 4 5 6 7 8 9 10; do ./minidock -n t$i -l $L true; done
t1=$(cut -d' ' -f1 /proc/uptime)
for i in 1 2 3 4 5 6 7 8 9 10; do runc run -b $D/bundle r$i < /dev/null; done
t2=$(cut -d' ' -f1 /proc/uptime)
awk -v a=$t0 -v b=$t1 -v c=$t2 'BEGIN {printf "  minidock: %.0f ms per container   runc: %.0f ms per container\n", (b-a)*100, (c-b)*100}'
echo "### leftovers: cgroups $(find /sys/fs/cgroup/minidock -mindepth 1 -type d | wc -l), veths $(ip -br link | grep -c md-)"
