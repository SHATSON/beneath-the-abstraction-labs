#!/bin/sh
# run.sh - make a small database, look at its first bytes, then walk its table B-tree
rm -f people.db
sqlite3 people.db <<'SQL'
PRAGMA page_size = 4096;
CREATE TABLE people(id INTEGER PRIMARY KEY, name TEXT, age INTEGER, score REAL);
INSERT INTO people(name, age, score) VALUES ('Ada', 36, 9.5), ('Linus', 54, NULL), ('Grace', 85, 7.25);
SQL
echo "### the first 112 bytes"
od -A d -t x1 -N 112 people.db
echo "### three rows: everything fits on the table's root page"
python3.12 walk.py people.db people
echo "### 5000 more rows: the root becomes an interior page"
sqlite3 people.db "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n WHERE i<5000)
  INSERT INTO people(name, age, score) SELECT 'person-' || i, i % 100, i / 7.0 FROM n;"
python3.12 walk.py people.db people > tree.txt; head -12 tree.txt
echo "..."; tail -3 tree.txt
echo "leaf pages: $(grep -c "^  page" tree.txt); sqlite3's own count (pages, leaves, interior):"
sqlite3 people.db "SELECT count(*), sum(pagetype='leaf'), sum(pagetype='internal') FROM dbstat WHERE name='people';" 2>&1
