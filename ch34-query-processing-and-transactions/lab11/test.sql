-- test.sql - the flat index access method: build, plan, scan, insert, vacuum, compare with btree
\timing off
DROP EXTENSION IF EXISTS flatidx CASCADE;
DROP TABLE IF EXISTS wide;
CREATE EXTENSION flatidx;
SELECT amname, amtype, amhandler FROM pg_am WHERE amname = 'flat';

-- 1 million wide rows: k has 10,000 distinct values; each row carries ~200 bytes of padding
CREATE TABLE wide (id int, k int, tag text, pad text);
INSERT INTO wide SELECT i, i % 10000, 'tag' || (i % 500), repeat('x', 200) FROM generate_series(1, 1000000) i;
CREATE INDEX wide_k_flat ON wide USING flat (k);
CREATE INDEX wide_tag_flat ON wide USING flat (tag);
VACUUM ANALYZE wide;
SELECT count(*) FROM wide;                       -- read the table once: the timings below then come from memory (OS page cache), not disk
SELECT * FROM flat_stats('wide_k_flat');
SELECT relname, pg_size_pretty(pg_relation_size(oid)) AS size FROM pg_class WHERE relname IN ('wide', 'wide_k_flat', 'wide_tag_flat');

\echo '### the planner chooses the flat index on its own'
EXPLAIN (ANALYZE, BUFFERS, COSTS ON, TIMING OFF, SUMMARY ON) SELECT count(*) FROM wide WHERE k = 42;
\echo '### the same query forced to a sequential scan'
SET enable_indexscan = off;
EXPLAIN (ANALYZE, BUFFERS, COSTS ON, TIMING OFF, SUMMARY ON) SELECT count(*) FROM wide WHERE k = 42;
RESET enable_indexscan;
\echo '### text keys use the text opclass: the scan calls texteq on every entry'
EXPLAIN (ANALYZE, BUFFERS, COSTS OFF, TIMING OFF, SUMMARY OFF) SELECT count(*) FROM wide WHERE tag = 'tag7';
\echo '### an operator the opclass does not have: the index cannot be used'
EXPLAIN (COSTS OFF) SELECT count(*) FROM wide WHERE k < 42;

\echo '### inserts after the build, deletes and VACUUM'
INSERT INTO wide SELECT 2000000 + i, 42, 'new', 'y' FROM generate_series(1, 5) i;
DELETE FROM wide WHERE k = 42 AND id < 500000;
VACUUM wide;
SELECT * FROM flat_stats('wide_k_flat');    -- still 1,000,005 entries?
VACUUM (INDEX_CLEANUP ON) wide;
SELECT * FROM flat_stats('wide_k_flat');
SET enable_seqscan = off;  SELECT count(*) AS via_flat FROM wide WHERE k = 42;
RESET enable_seqscan; SET enable_indexscan = off; SELECT count(*) AS via_seqscan FROM wide WHERE k = 42; RESET enable_indexscan;

\echo '### against a btree on the same column'
CREATE INDEX wide_k_btree ON wide (k);
EXPLAIN (ANALYZE, BUFFERS, COSTS ON, TIMING OFF, SUMMARY ON) SELECT count(*) FROM wide WHERE k = 43;
SELECT relname, pg_size_pretty(pg_relation_size(oid)) AS size FROM pg_class WHERE relname IN ('wide_k_flat', 'wide_k_btree');
\echo '### flat_stats checks what it is given'
SELECT flat_stats('wide_k_btree');
DROP INDEX wide_k_btree;
