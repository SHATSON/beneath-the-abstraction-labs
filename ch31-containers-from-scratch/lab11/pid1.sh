#!/bin/sh
# pid1.sh - what is special about PID 1 in a PID namespace: signals and zombies.
gcc -O2 -Wall -static -o miniinit miniinit.c || exit 1
state() {   # state NSPID : list the processes in the namespace of host pid NSPID
  nsenter -t $1 -p -m ps -o pid,stat,comm 2>/dev/null | sed 's/^/    /'
}
echo "### 1. a program that ignores nothing, run as PID 1"
unshare -pf --mount-proc sleep 100 & sleep 2; P=$(pgrep -x -n sleep)
kill -TERM $P; sleep 1
if kill -0 $P 2>/dev/null; then echo "  SIGTERM to PID 1 (sleep, no handler): still running"; else echo "  SIGTERM: exited"; fi
kill -KILL $P; wait 2>/dev/null; echo "  SIGKILL from the parent namespace: $(kill -0 $P 2>/dev/null && echo running || echo gone)"
echo "### 2a. a shell script as PID 1 with the same kind of orphans"
unshare -pf --mount-proc sh /lab/lab11/orphans.sh & sleep 3; P=$(pgrep -f -n "orphans.sh")
echo "  processes in the namespace after 3 s:"; state $P
kill -TERM $P; sleep 2; kill -KILL $P 2>/dev/null; wait 2>/dev/null
echo "### 2b. a Python server as PID 1"
unshare -pf --mount-proc python3 /lab/lab11/server.py & sleep 4; P=$(pgrep -f -n "server.py")
echo "  processes in the namespace after 4 s:"; state $P
kill -TERM $P; sleep 2
echo "  after SIGTERM: $(kill -0 $P 2>/dev/null && echo 'still running' || echo exited)"
kill -KILL $P 2>/dev/null; wait 2>/dev/null
echo "### 3. the Python server under miniinit"
unshare -pf --mount-proc ./miniinit python3 /lab/lab11/server.py & sleep 4; P=$(pgrep -x -n miniinit)
echo "  processes in the namespace after 4 s:"; state $P
kill -TERM $P; wait
