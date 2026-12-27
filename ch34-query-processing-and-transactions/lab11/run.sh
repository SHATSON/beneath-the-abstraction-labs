#!/bin/sh
# run.sh - build and install the extension, run the tests, then crash the server and check the index
set -e
make -C flatidx -s && make -C flatidx -s install >/dev/null
psql -d lab -X -f test.sql 2>&1
echo '### crash: insert 1,000 rows with k = -1, kill the server without a checkpoint, restart'
psql -d lab -Xqc "INSERT INTO wide SELECT 3000000 + i, -1, 'crash', 'z' FROM generate_series(1, 1000) i"
pg_ctlcluster 16 main stop -m immediate
pg_ctlcluster 16 main start
grep -E "redo (starts|done)" /var/log/postgresql/postgresql-16-main.log | tail -2 | sed 's/^.*LOG: */  /'
psql -d lab -Xqc "SET enable_seqscan = off" -c "EXPLAIN (COSTS OFF) SELECT count(*) FROM wide WHERE k = -1" -c "SELECT count(*) AS after_recovery_via_flat FROM wide WHERE k = -1"
