#!/bin/sh
# contention.sh - sysbench oltp_read_write against PostgreSQL with 8 threads: shrink the table to force
# lock conflicts, and compare deadlock_timeout = 1 s (the default) with 10 ms
SB="sysbench --db-driver=pgsql --pgsql-user=root --pgsql-db=sbtest --pgsql-host=/var/run/postgresql --tables=1"
LOG=/var/log/postgresql/postgresql-16-main.log
deadlocks() { psql -d postgres -Atc "select deadlocks from pg_stat_database where datname = 'sbtest'"; }
for timeout in 1s 10ms; do
  psql -d postgres -qc "alter system set deadlock_timeout = '$timeout'" -c "select pg_reload_conf()" >/dev/null
  for rows in 10 100 10000; do
    $SB --table-size=$rows cleanup >/dev/null 2>&1; $SB --table-size=$rows prepare >/dev/null 2>&1
    before=$(deadlocks); start=$(wc -l < $LOG)
    $SB --table-size=$rows --threads=8 --time=10 oltp_read_write run > run.txt 2>&1
    after=$(deadlocks)
    dup=$(tail -n +$((start + 1)) $LOG | grep -c 'duplicate key value')
    tps=$(awk '/transactions:/ {gsub(/\(/,"",$3); print $3}' run.txt)
    err=$(awk '/ignored errors:/ {print $3}' run.txt)
    p95=$(awk '/95th percentile:/ {print $3}' run.txt)
    printf 'deadlock_timeout %-5s rows %6s: %8s tps  p95 %8s ms  retried %4s = deadlocks %4s + duplicate keys %4s\n' \
      "$timeout" "$rows" "$tps" "$p95" "$err" "$((after - before))" "$dup"
  done
done
psql -d postgres -qc "alter system reset deadlock_timeout" -c "select pg_reload_conf()" >/dev/null
rm -f run.txt
