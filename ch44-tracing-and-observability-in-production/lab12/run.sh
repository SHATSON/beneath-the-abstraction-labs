#!/bin/sh
# run.sh - start the stack, run 8 minutes of traffic, and let the sealed incident happen in the middle.
echo '{"pool_size": 4, "cache_ttl_s": 60, "log_sampling": 1.0}' > inventory.json
rm -rf logs tsdb spans.jsonl positions.json; mkdir logs
python3 collector.py > collector.out 2>&1 &
prometheus --config.file=prometheus.yml --storage.tsdb.path=tsdb --web.listen-address=127.0.0.1:9090 > prom.out 2>&1 &
for s in "frontend 8101" "orders 8102" "inventory 8103"; do python3 service.py $s > /dev/null 2>&1 & done
sleep 3; date +%s > start
sealed/incident.sh 240 &
python3 load.py 480 5; date +%s > end
