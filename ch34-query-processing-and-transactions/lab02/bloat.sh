#!/bin/sh
# bloat.sh - pgbench's update-heavy TPC-B-like workload for 20 s with autovacuum off, then on
pgbench -q -i -s 10 lab > /dev/null 2>&1
size() { psql -X -At lab -c "SELECT pg_size_pretty(pg_relation_size('pgbench_accounts')) || ', ' || n_dead_tup || ' dead tuples, ' || n_tup_upd || ' updates (' || n_tup_hot_upd || ' HOT)' FROM pg_stat_user_tables WHERE relname = 'pgbench_accounts'"; }
echo "pgbench_accounts after initialization: $(size)"
psql -q lab -c "ALTER TABLE pgbench_accounts SET (autovacuum_enabled = off)"
pgbench -c 4 -j 2 -T 20 lab 2>&1 | grep -E '^tps|^latency average'
echo "after 20 s, autovacuum off: $(size)"
psql -q lab -c "VACUUM pgbench_accounts"
echo "after VACUUM:               $(size)   (space is reused, not returned)"
psql -q lab -c "VACUUM FULL pgbench_accounts"
echo "after VACUUM FULL:          $(size)"
