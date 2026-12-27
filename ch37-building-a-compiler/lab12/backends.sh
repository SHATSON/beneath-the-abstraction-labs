#!/bin/sh
# backends.sh - build lex.tiny with every back end in this chapter, check each against tokens.c on
# big.tiny (30 copies of lex.tiny), and time them
T=..; CL=$T/tc-cl/target/release/tc-cl
for i in $(seq 30); do cat lex.tiny; done > big.tiny; ../tokens big.tiny > want.txt
$T/tc --stack lex.tiny > l.stack.s && gcc -o lex.stack l.stack.s
$T/tc -O0 lex.tiny > l.O0.s && gcc -o lex.O0 l.O0.s
$T/tc -O1 lex.tiny > l.O1.s && gcc -o lex.O1 l.O1.s
$T/tc --emit-tir lex.tiny > l.tir && $CL l.tir l.o && gcc -o lex.cl l.o
$T/tc --emit-llvm lex.tiny > l.ll && clang -O2 -o lex.llvm l.ll
$T/tc --target=riscv64 lex.tiny > l.rv.s && riscv64-linux-gnu-gcc -static -o lex.rv l.rv.s
gcc -w -x c -Dint=long -O2 -o lex.gcc lex.tiny
for b in stack O0 O1 cl llvm gcc; do ./lex.$b < big.tiny | cmp -s - want.txt && echo "lex.$b: same" || echo "lex.$b: DIFFERENT"; done
qemu-riscv64 ./lex.rv < big.tiny | cmp -s - want.txt && echo "lex.rv (qemu): same" || echo "lex.rv: DIFFERENT"
hyperfine -N -w 3 -m 10 --input big.tiny --output null --export-json lex.json \
  ../tokens\ big.tiny ./lex.stack ./lex.O0 ./lex.O1 ./lex.cl ./lex.llvm ./lex.gcc > /dev/null 2>&1
python3 -c "
import json
for x in json.load(open('lex.json'))['results']: print('%-18s %6.1f ms' % (x['command'], x['median'] * 1000))"
