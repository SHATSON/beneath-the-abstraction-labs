#!/bin/sh
# run.sh - the three challenges, broadcast with and without a partition
P=python3
$P mael.py echo --nodes 1 --rate 200 --time 2
$P mael.py unique --nodes 3 --rate 500 --time 3 --partition 1:1
$P mael.py broadcast --nodes 5 --rate 100 --time 4
$P mael.py broadcast --nodes 5 --rate 100 --time 4 --partition 1:2
