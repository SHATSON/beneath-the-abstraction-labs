# prelude.sh - sourced by every lab's run.sh: a sane PATH and the pseudo-file systems that
# the guest's minimal init (labinit) doesn't mount.
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin HOME=/root
mount -t cgroup2 cgroup2 /sys/fs/cgroup 2>/dev/null
mount -t securityfs securityfs /sys/kernel/security 2>/dev/null
mount -t tmpfs tmpfs /run 2>/dev/null; mount -t tmpfs tmpfs /tmp 2>/dev/null
mkdir -p /dev/pts && mount -t devpts devpts /dev/pts 2>/dev/null
ip link set lo up
