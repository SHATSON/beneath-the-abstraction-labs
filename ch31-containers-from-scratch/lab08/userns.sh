#!/bin/sh
# userns.sh - user namespaces: an unprivileged user becomes "root" in a namespace of its own,
# with capabilities that count only for resources that namespace owns.
echo "### the sysctls that allow this"
echo "  user.max_user_namespaces = $(cat /proc/sys/user/max_user_namespaces)"
echo "  kernel.apparmor_restrict_unprivileged_userns = $(cat /proc/sys/kernel/apparmor_restrict_unprivileged_userns)"
mkdir -p /home/alice/c && cp -a /srv/images/busybox /home/alice/c/rootfs && chown -R alice:alice /home/alice/c
cd /home/alice
su -s /bin/sh alice -c '
echo "### 1. alice outside: $(id)"
echo "### 2. alice in a new user namespace, mapped to root"
unshare --user --map-root-user sh -c "
  echo \"  id: \$(id)\"
  echo \"  uid_map: \$(cat /proc/self/uid_map)\"
  echo \"  CapEff: \$(grep CapEff /proc/self/status | cut -f2)\"
  echo \"  /etc/shadow as seen here: \$(ls -ln /etc/shadow | cut -d\" \" -f1,3,4)\"
  cat /etc/shadow 2>&1 | head -1 | sed \"s/^/  /\"
  hostname inner 2>&1 | sed \"s/^/  hostname, host UTS namespace: /\"
  unshare --uts sh -c \"hostname inner && echo \\\"  hostname in a UTS namespace it owns: \\\$(hostname)\\\"\"
  unshare --mount sh -c \"mount -t tmpfs t /mnt && echo \\\"  tmpfs mounted in its own mount namespace: \\\$(findmnt -no SOURCE,FSTYPE /mnt)\\\"\"
  ip link add v0 type veth peer name v1 2>&1 | sed \"s/^/  veth in the host network namespace: /\"
"
echo "### 3. a full range of ids from /etc/subuid, through newuidmap"
grep alice /etc/subuid | sed "s/^/  \/etc\/subuid: /"
touch /home/alice/c/rootfs/tmp/x
unshare --user --map-auto --map-root-user sh -c "
  echo \"  uid_map:\"; sed \"s/^/   /\" /proc/self/uid_map
  chown 1000:1000 /home/alice/c/rootfs/tmp/x && echo \"  chown to 1000 inside: ok\""
echo "  on the host the file now belongs to uid $(stat -c %u /home/alice/c/rootfs/tmp/x)"
echo "### 4. a rootless container: user, mount, PID, UTS, IPC and network namespaces, chroot"
unshare --user --map-root-user --mount --pid --uts --ipc --net --fork sh -c "
  mount --rbind /home/alice/c/rootfs /home/alice/c/rootfs
  mount -t proc proc /home/alice/c/rootfs/proc
  hostname rootless
  exec chroot /home/alice/c/rootfs /bin/sh -c \"echo \\\"  inside: \\\$(hostname), uid \\\$(id -u), pids: \\\$(ps -o pid,comm | tr -s \\\" \\\" | tr \\\"\\\\n\\\" \\\" \\\")\\\"; ip link | grep -c mtu | sed \\\"s/^/  network interfaces: /\\\"\"
"
'
echo "### 5. from the host, the rootless container processes belong to alice"
su -s /bin/sh alice -c 'unshare --user --map-root-user --pid --fork sleep 5' & sleep 2
ps -o user,pid,comm -C sleep | sed 's/^/  /'; wait
