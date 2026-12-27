#!/bin/sh
# ovl.sh - overlayfs, the file system behind container images: read-only layers stacked
# under one writable layer, with copy-up on write and whiteouts for deletions.
B=/var/lib/lab4; rm -rf $B; mkdir -p $B && cd $B
mkdir -p base/etc base/bin base/proc base/dev base/tmp app/etc app/srv up work merged
echo "base os-release v1" > base/etc/os-release; echo "motd from base" > base/etc/motd
cp /srv/images/busybox/bin/busybox base/bin/; for a in sh ls cat; do ln -s busybox base/bin/$a; done
dd if=/dev/zero of=base/bin/bigfile bs=1M count=50 status=none
echo "app config" > app/etc/app.conf; mkdir -p app/srv/data; echo "seed" > app/srv/data/seed.txt
# lowerdir: leftmost is the top. app sits above base; up is the container's private layer.
mount -t overlay overlay -o lowerdir=app:base,upperdir=up,workdir=work merged
echo "### mounted: $(findmnt -no OPTIONS merged | cut -c1-90)"
echo "### the merged view"; (cd merged && find . -type f -o -type l | sort | sed 's/^/  /')
echo "### 1. write to a file that lives in a lower layer: copy-up"
echo "edited in the container" >> merged/etc/motd
echo "  merged/etc/motd: $(tr '\n' '|' < merged/etc/motd)"
echo "  base/etc/motd (unchanged): $(cat base/etc/motd)"
echo "  upper layer now holds: $(cd up && find . -type f | tr '\n' ' ')"
echo "### 2. append one byte to a 50 MiB lower file"
du -sh up | sed 's/^/  upper before: /'
t0=$(cut -d' ' -f1 /proc/uptime); echo x >> merged/bin/bigfile; t1=$(cut -d' ' -f1 /proc/uptime)
du -sh up | sed 's/^/  upper after:  /'; echo "  the append took $(awk -v a=$t0 -v b=$t1 'BEGIN {print b - a}') s"
echo "### 3. delete a lower file: a whiteout"
rm merged/etc/os-release
echo "  merged: $(ls merged/etc | tr '\n' ' ')"
ls -l up/etc/os-release | sed 's/^/  upper: /'
echo "### 4. replace a lower directory: an opaque directory"
rm -rf merged/srv/data; mkdir merged/srv/data; echo "fresh" > merged/srv/data/new.txt
echo "  merged/srv/data: $(ls merged/srv/data)"
echo "  xattrs on up/srv/data: $(python3 -c 'import os; p="up/srv/data"; print({a: os.getxattr(p, a) for a in os.listxattr(p)})')"
echo "  app/srv/data still has: $(ls app/srv/data)"
echo "### 5. two containers share the lower layers, each with its own upper layer"
mkdir -p up2 work2 merged2
mount -t overlay overlay -o lowerdir=app:base,upperdir=up2,workdir=work2 merged2
echo "  container 2 sees motd: $(tr '\n' '|' < merged2/etc/motd)  os-release: $(cat merged2/etc/os-release)"
echo "  space used: base $(du -sh base | cut -f1), app $(du -sh app | cut -f1), up $(du -sh up | cut -f1), up2 $(du -sh up2 | cut -f1)"
echo "### 6. writing to a lower layer directly while mounted (don't)"
echo "changed underneath" > app/etc/app.conf
echo "  merged/etc/app.conf: $(cat merged/etc/app.conf)"
echo "### 7. run a container on the merged tree"
/lab/lab02/minirun $B/merged2 box4 /bin/busybox sh -c 'echo "  inside: $(cat /etc/motd); files in /etc: $(ls /etc | tr "\n" " ")"; echo hello > /etc/written-inside'
echo "  the write landed in: $(cd up2 && find . -name written-inside)"
umount merged merged2
