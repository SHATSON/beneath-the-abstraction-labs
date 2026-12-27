#!/bin/sh
# grid.sh - run wrk against each server at several connection counts; one CSV line per run.
echo "server,conns,req_per_s,p50_us,p90_us,p99_us"
for s in threaded:9102 select:9103 poll:9104 epoll_lt:9105 epoll_et:9106; do
  name=${s%:*}; port=${s#*:}
  for c in 10 100 1000; do
    wrk -t1 -c$c -d5s --latency http://127.0.0.1:$port/ > /tmp/wrk.out 2>&1
    awk -v n=$name -v c=$c '
      function us(x) { if (x ~ /ms$/) return x * 1000; if (x ~ /us$/) return x + 0; if (x ~ /s$/) return x * 1e6; return x }
      / 50%/ { p50 = us($2) } / 90%/ { p90 = us($2) } / 99%/ { p99 = us($2) }
      /Requests\/sec/ { rps = $2 }
      END { printf "%s,%d,%.0f,%.0f,%.0f,%.0f\n", n, c, rps, p50, p90, p99 }' /tmp/wrk.out
  done
done
