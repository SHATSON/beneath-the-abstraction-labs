#!/bin/sh
# run.sh - a three-OSD Ceph cluster: write, lose one OSD, lose two, recover
./setup.sh > setup.log 2>&1
python3.12 /usr/bin/ceph -s
python3.12 experiment.py 2>/dev/null
./teardown.sh
