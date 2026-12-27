#!/bin/sh
# run.sh - Ceph + radosgw as an S3 store
./setup.sh > setup.log 2>&1 || { tail setup.log; exit 1; }; tail -1 setup.log
../venv/bin/python s3lab.py
./teardown.sh
