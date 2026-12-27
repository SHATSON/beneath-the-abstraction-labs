#!/bin/sh
# test.sh - run a shell in the busybox image with minirun and look around from inside.
R=/srv/images/busybox
M0=$(grep -c . /proc/mounts); cp /proc/mounts /tmp/mounts.before
./minirun $R box2 /bin/sh -c '
  echo "hostname: $(hostname)  my pid: $$  uid: $(id -u)"
  echo "--- ps"; ps -o pid,user,comm
  echo "--- mounts"; cat /proc/mounts
  echo "--- / contains"; ls /
  echo "--- can I see the host disk?"; ls /srv 2>&1; ls /.oldroot 2>&1
  echo "--- network"; ip link 2>&1 | head -2
  echo "--- the kernel is still the host kernel"; uname -r
  exit 7'
echo "exit status seen on the host: $?"
echo "### propagation of / on this host: $(findmnt -no PROPAGATION /)"
echo "### the same without making mounts private:"
./minirun --keep-shared $R box2b /bin/true; echo "exit status: $?"
echo "### now make / shared, as systemd does at boot, and try both again:"
mount --make-rshared /; echo "propagation of /: $(findmnt -no PROPAGATION /)"
./minirun --keep-shared $R box2c /bin/true; echo "exit status: $?"
./minirun $R box2d /bin/true; echo "exit status: $?"
mount --make-rprivate /
echo "### mounts in the host namespace before: $M0, after: $(grep -c . /proc/mounts)"
diff /tmp/mounts.before /proc/mounts
