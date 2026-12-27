#!/bin/sh
# diag_logs.sh - step 3, why: ship the logs, then ask what inventory said that was not a request line.
python3 logstore.py & sleep 1
python3 ship.py
python3 logql.py 'sum by (level) (count_over_time({service=~".+"}[3600s]))'
python3 logql.py '{service="inventory"} != "request" != "slow query"' 5
python3 logql.py 'sum by (service) (count_over_time({service="inventory", level="warning"}[3600s]))'
