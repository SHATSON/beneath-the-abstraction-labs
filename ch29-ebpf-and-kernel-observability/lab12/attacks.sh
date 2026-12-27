#!/bin/sh
# attacks.sh - generate one benign and one suspicious instance of each rule's event.
sleep 1
cat /etc/hostname > /dev/null                              # benign: read under /etc
# R1: a "web service" (python3) that runs a shell, as a command-injection exploit would
python3 -c 'import subprocess; subprocess.run(["/bin/sh", "-c", "id > /dev/null"])'
# R2: reading /etc/shadow
cat /etc/shadow > /dev/null
# R3: writing below /etc
echo "# tampered" >> /etc/hosts
# R4: attaching to another process with ptrace (strace -p uses PTRACE_SEIZE)
sleep 30 & V=$!; timeout 2 strace -p $V -o /dev/null; kill $V
# R5: fileless execution: copy a binary into a memfd and exec it from there
python3 - <<'PY'
import os
fd = os.memfd_create("payload")
os.write(fd, open("/usr/bin/true", "rb").read())
pid = os.fork()
if pid == 0:
    os.execv(f"/proc/self/fd/{fd}", ["payload"])
os.waitpid(pid, 0)
PY
