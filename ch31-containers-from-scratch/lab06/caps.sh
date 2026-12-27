#!/bin/sh
# caps.sh - root's power split into capabilities: drop them one at a time and watch exactly
# one class of operation fail. capsh --drop removes a capability from the bounding set, so
# even uid 0 can't have it after the exec.
sysctl -qw net.ipv4.ping_group_range="1 0"      # no unprivileged ICMP sockets: ping needs CAP_NET_RAW
try() {   # try CAP DESCRIPTION COMMAND : run COMMAND with and without CAP
  ok=$(sh -c "$3" >/dev/null 2>&1 && echo ok || echo FAIL)
  no=$(capsh --drop=$1 -- -c "$3" 2>&1 >/dev/null | tail -1); [ -z "$no" ] && no=ok
  printf "  %-22s %-28s with: %-4s without: %s\n" "$1" "$2" "$ok" "$no"
}
echo "### uid $(id -u), effective capabilities: $(grep CapEff /proc/self/status | cut -f2)"
capsh --decode=$(grep CapEff /proc/self/status | cut -f2) | cut -c1-120
echo "### one capability, one kind of operation"
cd /tmp; touch f
try cap_chown        "chown a file"              "chown 1000 /tmp/f"
try cap_net_raw      "ping (raw socket)"         "busybox ping -c1 -W1 127.0.0.1"
try cap_net_bind_service "bind port 80"          "timeout 1 busybox nc -l -p 80; [ \$? -eq 124 ]"
try cap_sys_admin    "mount a tmpfs"             "unshare -m mount -t tmpfs t /mnt"
try cap_sys_time     "set the clock"             "date -s \"\$(date)\""
chmod 000 /tmp/f
try cap_dac_override "read a mode-000 file"      "cat /tmp/f"
try cap_dac_override,cap_dac_read_search "  ...dropping both" "cat /tmp/f"
chmod 644 /tmp/f
su -s /bin/sh nobody -c 'exec sleep 60' & sleep 1; SP=$(pgrep -u nobody -x sleep)
try cap_kill         "signal nobody's process"  "kill -0 $SP"
try cap_mknod        "create a device node"      "mknod /tmp/null2 c 1 3 && rm /tmp/null2"
echo "### a process with the Docker default set (14 capabilities)"
DOCKER=cap_chown,cap_dac_override,cap_fowner,cap_fsetid,cap_kill,cap_setgid,cap_setuid,cap_setpcap,cap_net_bind_service,cap_net_raw,cap_sys_chroot,cap_mknod,cap_audit_write,cap_setfcap
ALL=$(capsh --print | sed -n 's/^Bounding set =//p')
DROP=$(echo $ALL | tr ',' '\n' | grep -vxF "$(echo $DOCKER | tr ',' '\n')" | paste -sd,)
capsh --drop=$DROP -- -c '
  echo "  CapBnd: $(grep CapBnd /proc/self/status | cut -f2) = $(capsh --decode=$(grep CapBnd /proc/self/status | cut -f2) | cut -d= -f2 | tr , " " | wc -w) capabilities"
  unshare -m true 2>&1 | sed "s/^/  unshare -m: /"
  hostname evil 2>&1 | sed "s/^/  hostname: /"
  mknod /tmp/vda b 252 0 && echo "  mknod of a block device: allowed (the devices cgroup is what stops its use)"; rm -f /tmp/vda'
echo "### no way back: a setuid-root chown, run by user alice"
cp /usr/bin/chown /tmp/chown-suid; chmod u+s /tmp/chown-suid; touch /tmp/g
su -s /bin/sh alice -c '/tmp/chown-suid alice /tmp/g && echo "  full bounding set: chown worked, /tmp/g owner: $(stat -c %U /tmp/g)"'
capsh --drop=cap_chown -- -c "su -s /bin/sh alice -c '/tmp/chown-suid root /tmp/g; echo \"  cap_chown dropped from the bounding set: exit \$?, owner still \$(stat -c %U /tmp/g)\"'"
kill $SP
