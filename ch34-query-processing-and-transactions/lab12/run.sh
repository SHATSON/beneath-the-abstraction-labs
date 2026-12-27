#!/bin/sh
# run.sh - the six TPC-H queries against DuckDB, then an interactive session
../venv/bin/python tinydb.py --sf 0.1 bench
../venv/bin/python tinydb.py --sf 0.1 repl < session.sql
