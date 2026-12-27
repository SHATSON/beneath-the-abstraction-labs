#!/bin/sh
# run.sh - a Jepsen-style test of etcd: 60 s with linearizable reads, 60 s with serializable reads
(cd ../lincheck && GOFLAGS=-mod=mod GOPROXY=off go build -o lincheck .)
python3 etcdtest.py 60
python3 etcdtest.py 60 serializable
