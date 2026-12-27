#!/bin/sh
# run.sh - a private session bus, the service, busctl, a monitor and the client
cd /home/claude/ch22/lab10
eval $(dbus-daemon --session --fork --print-address=1 --print-pid=1 | \
       { read a; read p; echo "DBUS_SESSION_BUS_ADDRESS=$a; BUSPID=$p"; })
export DBUS_SESSION_BUS_ADDRESS
echo "bus: $DBUS_SESSION_BUS_ADDRESS (dbus-daemon pid $BUSPID)"
dbus-monitor --session "type='signal',interface='org.example.Counter'" > monitor.txt 2>&1 &
MON=$!
./counterd > counterd.txt 2>&1 &
sleep 0.5
echo "--- busctl --user list (names on this bus):"
busctl --user list --no-pager | awk 'NR==1 || /org.example|counterd/' | cut -c1-90
echo "--- busctl --user introspect:"
busctl --user introspect --no-pager org.example.Counter /org/example/Counter org.example.Counter
echo "--- busctl --user call Add 5:"
busctl --user call org.example.Counter /org/example/Counter org.example.Counter Add i 5
echo "--- client:"
./counter
echo "--- busctl --user get-property:"
busctl --user get-property org.example.Counter /org/example/Counter org.example.Counter Value
busctl --user call org.example.Counter /org/example/Counter org.example.Counter Quit
sleep 0.3
kill $MON; kill $BUSPID
echo "--- counterd output:"; cat counterd.txt
echo "--- monitor (signals only):"; grep -A1 -E '^signal' monitor.txt | grep -vE '^--$' | cut -c1-150
