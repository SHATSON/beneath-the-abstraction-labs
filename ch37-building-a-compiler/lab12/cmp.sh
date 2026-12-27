#!/bin/sh
# cmp.sh - Tiny's lexer, compiled by tc, against Lab 1's lexer in C, on every .tiny file we have
n=0; bad=0
for f in ../tests/*.tiny ../bench/*.tiny lex.tiny; do
  ../tokens $f > /tmp/want.txt
  ./lex < $f > /tmp/got.txt
  n=$((n + 1))
  if ! cmp -s /tmp/want.txt /tmp/got.txt; then bad=$((bad + 1)); echo "differs: $f"; fi
done
echo "$n files, $bad differ, $(./lex < lex.tiny | wc -l) tokens in lex.tiny"
