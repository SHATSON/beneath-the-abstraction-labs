#!/bin/sh
# run.sh - read the plan of a slow query, fix it in two steps, then fix a bad row estimate
psql -q lab -f setup.sql > /dev/null 2>&1
Q=$(grep -v '^--' query.sql)
plan() { psql -X lab -c "EXPLAIN (ANALYZE, BUFFERS, COSTS ON) $Q" | grep -vE '^\(|^$|QUERY PLAN|^-+$'; }
echo "### 1. as written"; plan
echo "### 2. after CREATE INDEX ON orders (customer_id, order_date)"
psql -q lab -c "CREATE INDEX orders_cust_date ON orders (customer_id, order_date);"; plan
echo "### 3. after CREATE INDEX ON customers (lower(email)) and ANALYZE"
psql -q lab -c "CREATE INDEX customers_lower_email ON customers (lower(email)); ANALYZE customers;"; plan
echo "### 4. correlated columns: estimated vs actual rows"
C="SELECT * FROM customers WHERE city = 'city7' AND country = 'country0'"
psql -X lab -c "EXPLAIN ANALYZE $C" | grep -E 'Seq Scan|Bitmap|Index'
psql -q lab -c "CREATE STATISTICS customers_city_country (dependencies) ON city, country FROM customers; ANALYZE customers;"
echo "after CREATE STATISTICS ... (dependencies):"
psql -X lab -c "EXPLAIN ANALYZE $C" | grep -E 'Seq Scan|Bitmap|Index'
psql -X lab -At -c "SELECT dependencies FROM pg_stats_ext WHERE statistics_name = 'customers_city_country'"
