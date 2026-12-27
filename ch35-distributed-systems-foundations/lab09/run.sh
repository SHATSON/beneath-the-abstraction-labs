#!/bin/sh
# run.sh - a linearizable key-value store on Raft, checked with Porcupine
(cd ../lincheck && GOFLAGS=-mod=mod GOPROXY=off go build -o lincheck .)
python3 kvtest.py
ls -l violation-*.html | awk '{print "  " $5, $9}'
