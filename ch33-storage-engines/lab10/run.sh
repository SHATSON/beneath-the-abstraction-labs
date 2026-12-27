#!/bin/sh
# run.sh - the ARIES crash test with and without checkpoints, then with the WAL rule broken
python3.12 crashtest.py
echo "### the same test with pages written before their log records (BUG=nowal)"
BUG=nowal python3.12 crashtest.py
