#!/bin/sh
# run.sh - Raft log replication: random fault runs, then the Figure 8 scenario
python3 replicate.py
python3 figure8.py
