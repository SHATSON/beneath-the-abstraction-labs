#!/bin/sh
# sealed/incident.sh - the incident. Do not read this until you have written your diagnosis.
sleep "$1"
echo '{"pool_size": 1, "cache_ttl_s": 30, "log_sampling": 0.5}' > inventory.json   # "tuning" pushed by a deploy
