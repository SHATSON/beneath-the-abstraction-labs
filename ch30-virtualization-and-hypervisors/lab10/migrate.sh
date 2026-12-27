#!/bin/sh
# migrate.sh - live-migrate a running QEMU guest from the host into a network namespace "dst",
# over TCP across a veth link: 10.9.0.1 (host) -> 10.9.0.2 (dst). Both QEMUs share disk.qcow2.
# The guest prints a heartbeat on its serial port; each QEMU logs it to its own file.
# Usage: sudo ./migrate.sh [MAX_DOWNTIME_MS]
cd "$(dirname "$0")"
DT=${1:-300}
ip netns del dst 2>/dev/null; ip link del vm-a 2>/dev/null
ip netns add dst; ip -n dst link set lo up
ip link add vm-a type veth peer name vm-b netns dst
ip addr add 10.9.0.1/24 dev vm-a; ip link set vm-a up
ip -n dst addr add 10.9.0.2/24 dev vm-b; ip -n dst link set vm-b up
COMMON="-machine q35,accel=tcg -cpu qemu64 -m 512 -kernel ../vmlinuz \
  -append 'console=ttyS0 root=/dev/vda rw init=/sbin/labinit quiet' \
  -drive file=disk.qcow2,format=qcow2,if=virtio -display none -no-reboot"
rm -f src.log dst.log
eval qemu-system-x86_64 $COMMON -serial file:src.log -qmp unix:src.qmp,server,nowait &
SRC=$!
sleep 20                                       # let it boot and start its heartbeat
eval ip netns exec dst qemu-system-x86_64 $COMMON -serial file:dst.log -qmp unix:dst.qmp,server,nowait \
  -incoming tcp:10.9.0.2:4444 &
sleep 2
qmp() {   # send one QMP command (after the capabilities handshake), print the reply
  printf '{"execute":"qmp_capabilities"}\n%s\n' "$2" | socat -t 2 - UNIX-CONNECT:$1 | tail -1
}
echo "source, last line before migration: $(tail -1 src.log | tr -d '\r')"
qmp src.qmp "{\"execute\":\"migrate-set-parameters\",\"arguments\":{\"downtime-limit\":$DT}}" > /dev/null
qmp src.qmp '{"execute":"migrate","arguments":{"uri":"tcp:10.9.0.2:4444"}}'
while :; do
  s=$(qmp src.qmp '{"execute":"query-migrate"}')
  case "$s" in *'"completed"'*|*'"failed"'*) break;; esac
  sleep 0.5
done
echo "$s" | python3 -c 'import json,sys; m=json.load(sys.stdin)["return"]; r=m.get("ram",{});
print("status", m["status"], "| total", m.get("total-time"), "ms | downtime", m.get("downtime"), "ms | setup", m.get("setup-time"), "ms");
print("RAM: transferred", r.get("transferred"), "bytes, duplicate (zero) pages", r.get("duplicate"), ", normal pages", r.get("normal"), ", dirty-sync rounds", r.get("dirty-sync-count"))'
echo "source state after: $(qmp src.qmp '{"execute":"query-status"}')"
sleep 8
echo "destination log, last lines:"; tail -3 dst.log | tr -d '\r'
kill $SRC; ip netns exec dst pkill -f "incoming tcp:10.9.0.2"; sleep 1
ip netns del dst
