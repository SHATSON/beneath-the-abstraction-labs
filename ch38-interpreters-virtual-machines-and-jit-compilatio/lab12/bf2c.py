# bf2c.py - translate a Brainfuck program to C, for comparison with the JIT: python3 bf2c.py prog.b > prog.c
import sys
src = open(sys.argv[1]).read()
out = ['#include <stdio.h>', '#include <stdint.h>', 'static uint8_t tape[65536];',
       'int main(void) { uint8_t *p = tape;']
body = {'+': '++*p;', '-': '--*p;', '>': '++p;', '<': '--p;', '.': 'putchar(*p);',
        ',': '{ int c = getchar(); *p = c == EOF ? 0 : c; }', '[': 'while (*p) {', ']': '}'}
out += [body[c] for c in src if c in body]
out.append('return 0; }')
print('\n'.join(out))
