-- mvcc.sql - watch PostgreSQL's tuple versions on a heap page with pageinspect
CREATE EXTENSION IF NOT EXISTS pageinspect;
DROP TABLE IF EXISTS acct CASCADE;
CREATE TABLE acct (id int PRIMARY KEY, owner text, balance int) WITH (autovacuum_enabled = off);
INSERT INTO acct VALUES (1, 'ada', 100), (2, 'bob', 200), (3, 'cy', 300);
CREATE OR REPLACE VIEW page0 AS
  SELECT lp, lp_flags, t_xmin AS xmin, t_xmax AS xmax, t_ctid AS ctid,
         CASE WHEN t_infomask2 & 16384 > 0 THEN 'HOT_UPDATED ' ELSE '' END ||
         CASE WHEN t_infomask2 & 32768 > 0 THEN 'HEAP_ONLY' ELSE '' END AS flags,
         t_data
  FROM heap_page_items(get_raw_page('acct', 0));
\echo '--- after INSERT of three rows (one transaction)'
SELECT * FROM page0;
UPDATE acct SET balance = balance - 10 WHERE id = 1;
UPDATE acct SET balance = balance - 10 WHERE id = 1;
DELETE FROM acct WHERE id = 3;
\echo '--- after two UPDATEs of id 1 and a DELETE of id 3 (three more transactions)'
SELECT * FROM page0;
SELECT ctid, xmin, xmax, * FROM acct ORDER BY id;
\echo '--- an UPDATE of an indexed column cannot be HOT: a new index entry is needed'
UPDATE acct SET id = 20 WHERE id = 2;
SELECT lp, lp_flags, xmin, xmax, ctid, flags FROM page0;
SELECT itemoffset, ctid, data FROM bt_page_items('acct_pkey', 1);
\echo '--- VACUUM: dead versions are removed, the HOT chain collapses to a redirect'
VACUUM acct;
SELECT lp, lp_flags, xmin, xmax, ctid, flags FROM page0;
SELECT itemoffset, ctid, data FROM bt_page_items('acct_pkey', 1);
