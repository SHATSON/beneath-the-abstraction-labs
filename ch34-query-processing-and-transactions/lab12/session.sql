-- session.sql - an interactive session, fed to tinydb.py repl
SELECT n_name, count(*) AS suppliers FROM supplier, nation WHERE s_nationkey = n_nationkey GROUP BY n_name ORDER BY suppliers DESC LIMIT 5;
EXPLAIN SELECT c_name, o_totalprice FROM customer, orders WHERE c_custkey = o_custkey AND o_totalprice > 400000 ORDER BY o_totalprice DESC LIMIT 3;
EXPLAIN ANALYZE SELECT c_name, o_totalprice FROM customer, orders WHERE c_custkey = o_custkey AND o_totalprice > 400000 ORDER BY o_totalprice DESC LIMIT 3;
SELECT c_name, o_totalprice FROM customer, orders WHERE c_custkey = o_custkey AND o_totalprice > 400000 ORDER BY o_totalprice DESC LIMIT 3;
SELECT l_returnflag, count(*) FROM lineitem WHERE l_quantity BETWEEN 1 AND 5 GROUP BY l_returnflag ORDER BY l_returnflag;
SELECT o_orderkey FROM orders WHERE o_totalprice >> 100;
SELECT nonsense FROM orders;
