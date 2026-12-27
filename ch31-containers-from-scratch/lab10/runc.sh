#!/bin/sh
# runc.sh - run the Lab 9 bundle with runc, the reference OCI runtime, and inspect what it built.
D=/var/lib/lab10; rm -rf $D; mkdir -p $D; cd $D
python3 /lab/lab09/mkimage.py /srv/images/busybox img v1 > /dev/null   # a fresh copy of the Lab 9 image
umoci unpack --image img:v1 bundle > /dev/null
notty() { python3 -c "import json,sys; f=sys.argv[1]; c=json.load(open(f)); c['process']['terminal']=False; json.dump(c,open(f,'w'),indent=2)" $1; }
echo "### runc's default spec: what a container gets unless told otherwise"
mkdir -p /tmp/spec && (cd /tmp/spec && runc spec) && python3 - <<'PY'
import json
c = json.load(open('/tmp/spec/config.json'))
p = c['process']; l = c['linux']
print("  capabilities (bounding):", ", ".join(x[4:].lower() for x in p['capabilities']['bounding']))
print("  namespaces:", ", ".join(n['type'] for n in l['namespaces']))
print("  noNewPrivileges:", p.get('noNewPrivileges'), "  seccomp:", 'seccomp' in l)
print("  maskedPaths:", len(l['maskedPaths']), "e.g.", ", ".join(l['maskedPaths'][:4]))
print("  readonlyPaths:", ", ".join(l['readonlyPaths']))
print("  mounts:", ", ".join(m['destination'] for m in c['mounts']))
PY
echo "### run the image's command"
echo "  process.terminal: $(python3 -c "import json; print(json.load(open('bundle/config.json'))['process']['terminal'])")"
echo "  namespaces in the bundle: $(python3 -c "import json; print(' '.join(n['type'] for n in json.load(open('bundle/config.json'))['linux']['namespaces']))")"
notty bundle/config.json   # umoci asks for a terminal; we have none here
runc run -b bundle lab10a < /dev/null > /tmp/o 2>&1; r=$?; sed "s/^/  | /" /tmp/o; echo "  exit: $r"
echo "### a long-running container, inspected from the host"
python3 - <<'PY'
import json
c = json.load(open('bundle/config.json'))
c['process']['args'] = ['sleep', '30']; c['process']['terminal'] = False
c['hostname'] = 'lab10'
json.dump(c, open('bundle/config.json', 'w'), indent=2)
PY
runc run -d -b bundle lab10b < /dev/null > /dev/null
sleep 2; runc list | sed 's/^/  /'
P=$(runc state lab10b | python3 -c "import json,sys; print(json.load(sys.stdin)['pid'])")
echo "  init pid on the host: $P"
echo "  $(grep -E '^(CapEff|NoNewPrivs|Seccomp):' /proc/$P/status | tr '\t\n' '  ')"
echo "  cgroup: $(cat /proc/$P/cgroup)"
echo "  namespaces different from the host's:"
for n in cgroup ipc mnt net pid user uts; do [ "$(readlink /proc/1/ns/$n)" != "$(readlink /proc/$P/ns/$n)" ] && printf " %s" $n; done; echo
echo "  runc exec into it:"; runc exec lab10b sh -c 'echo "   hostname $(hostname), ps:"; ps -o pid,comm | sed "s/^/   /"; cat /proc/kcore 2>&1 | head -c 80; echo; echo foo > /proc/sys/kernel/hostname 2>&1'
runc kill lab10b KILL; sleep 1; runc delete lab10b; echo "  after delete: $(runc list | wc -l) line(s) in runc list"
echo "### rootless: alice unpacks and runs the same image"
rm -rf /home/alice/l10; mkdir -p /home/alice/l10 && cp -r img /home/alice/l10/ && chown -R alice /home/alice/l10
su -s /bin/sh alice -c 'cd /home/alice/l10 && umoci --log info unpack --rootless --image img:v1 bundle 2>&1 | cut -c1-150; echo "  bundle: $(ls bundle | tr "\n" " ")"; echo "  rootless config: uidMappings $(python3 -c "import json; c=json.load(open(\"bundle/config.json\")); print(c[\"linux\"][\"uidMappings\"])")"; python3 -c "import json; f=\"bundle/config.json\"; c=json.load(open(f)); c[\"process\"][\"terminal\"]=False; json.dump(c,open(f,\"w\"))"; XDG_RUNTIME_DIR=/tmp/alice-run runc --root /tmp/alice-runc run -b bundle l10r < /dev/null; echo "  exit: $?"' 2>&1 | sed 's/^/ /'
