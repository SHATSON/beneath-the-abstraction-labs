#!/bin/sh
# run.sh - YCSB A, B, C, E on three engines, without and with an fsync per write
gcc -O2 -Wall -o ycsb ycsb.c -lsqlite3 -llmdb -lrocksdb -lm || exit 1
for sync in 0 1; do
  for e in sqlite lmdb rocksdb; do
    rm -rf d && mkdir d
    ./ycsb $e d 200000 200000 $sync
    [ $sync = 0 ] && echo "$e: $(du -sm d | cut -f1) MB on disk for ~205,000 records of 1000 B"
  done
done
echo "### why is the SQLite file so big? its pages by type, at 4096- and 8192-byte pages (20,000 records)"
for ps in 4096 8192; do
  rm -rf d && mkdir d && PAGE_SIZE=$ps ./ycsb sqlite d 20000 1 0 > /dev/null
  echo "page_size $ps: $(du -sm d | cut -f1) MB:" $(sqlite3 d/ycsb.sqlite "SELECT pagetype || '=' || count(*) FROM dbstat GROUP BY pagetype;")
done
echo "### WiredTiger and SQLite from Python (wt.py)"
python3.12 wt.py
