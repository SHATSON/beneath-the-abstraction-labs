#!/bin/sh
# run.sh - the join-order optimizer on TPC-H Q5, with naive and merged range estimates
../venv/bin/python optimize.py
echo
../venv/bin/python optimize.py --merge-ranges
