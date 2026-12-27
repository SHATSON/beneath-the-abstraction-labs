#!/bin/sh
# run.sh - model-check single-decree Paxos with 2 and 3 ballots, then try 4 with a state limit
python3 mc.py 2
python3 mc.py 3
python3 mc.py 4 4000000
