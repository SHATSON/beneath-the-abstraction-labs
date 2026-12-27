#!/bin/sh
# tests.sh - what can a command do inside landrun? Run as an unprivileged user.
L=/tmp/landrun; B=/tmp/box
t() { printf '%-48s ' "$*"; "$L" "$B" sh -c "$*" > /tmp/out.$$ 2>&1 && echo "ok   $(grep -v '^landrun:' /tmp/out.$$ | head -c 60 | tr '\n' ' ')" || echo "FAIL $(grep -v '^landrun:' /tmp/out.$$ | tail -1)"; }
echo "running as $(id -un), uid $(id -u)"
t 'ls /usr/bin | wc -l'
t 'cat /etc/hostname'
t 'ls /home'
t 'echo hello > /tmp/box/note && cat /tmp/box/note'
t 'echo hello > /tmp/elsewhere'
t 'rm -f /tmp/box/note && echo removed'
t 'python3 -c "import socket; socket.create_connection((\"127.0.0.1\", 22), 2)"'
t 'ln -s /etc/passwd /tmp/box/link'
