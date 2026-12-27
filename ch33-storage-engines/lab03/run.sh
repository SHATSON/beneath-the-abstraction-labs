#!/bin/sh
# run.sh - one random-write workload under four compaction configurations of RocksDB:
# measure write amplification, space amplification and random-read speed.
COMMON="--num=4000000 --value_size=400 --key_size=16 --compression_type=none --threads=1
  --write_buffer_size=8388608 --target_file_size_base=8388608 --max_bytes_for_level_base=33554432
  --reads=200000 --seed=42 --statistics=0"
run() {   # name, extra flags
  rm -rf /tmp/rdb
  db_bench --db=/tmp/rdb --benchmarks=fillrandom,waitforcompaction,stats,readrandom $COMMON "$@" > log.$NAME 2>&1
  python3.12 - "$NAME" <<'PY'
import re, sys, subprocess
name = sys.argv[1]; log = open(f"log.{name}").read()
fill = re.search(r"fillrandom\s*:\s*([\d.]+) micros/op (\d+) ops/sec", log)
read = re.search(r"readrandom\s*:\s*([\d.]+) micros/op (\d+) ops/sec.*?\((\d+) of (\d+) found\)", log)
ingest = float(re.findall(r"ingest: ([\d.]+) GB", log)[-1])
flush = float(re.findall(r"Flush\(GB\): cumulative ([\d.]+)", log)[-1])
comp = float(re.findall(r"Cumulative compaction: ([\d.]+) GB write", log)[-1])
levels = re.findall(r"^\s+(L\d+)\s+(\d+)/\d+\s+([\d.]+ [KMG]B)", log, re.M)
du = int(subprocess.run(["du", "-sm", "/tmp/rdb"], capture_output=True, text=True).stdout.split()[0])
live = int(read.group(3)) / int(read.group(4)) * 4_000_000 * 416 / 2**20 if read else 0
print(f"{name:<20} fill {int(fill.group(2)):>7} ops/s  write-amp {(flush + comp) / ingest:4.1f} "
      f"(user {ingest:.2f} GB, flush {flush:.2f}, compaction {comp:.2f})  disk {du} MB = {du / live:.2f} x live data ({live:.0f} MB)")
print(f"{'':<20} levels: {'  '.join(f'{l}:{n} files/{s}' for l, n, s in levels)}")
if read: print(f"{'':<20} readrandom {int(read.group(2)):>7} ops/s, {read.group(3)} of {read.group(4)} found")
PY
}
echo "4,000,000 random puts of 16+400 bytes, keys drawn from 4,000,000 (so ~63% are distinct)"
NAME=leveled           run --compaction_style=0
NAME=leveled-x4        run --compaction_style=0 --max_bytes_for_level_multiplier=4
NAME=universal         run --compaction_style=1
NAME=universal-sizeamp run --compaction_style=1 --universal_max_size_amplification_percent=25
