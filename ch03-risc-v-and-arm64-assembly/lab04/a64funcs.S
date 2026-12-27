// a64funcs.S - the same three routines in AArch64 assembly.
// Build: aarch64-linux-gnu-gcc -c -o a64funcs.o a64funcs.S
// Calling convention (AAPCS64): arguments x0-x7, result x0, return
// address in x30 (lr), callee-saved x19-x28, temporaries x9-x15.
        .text

// long fib(long n)
        .globl  fib
fib:
        mov     x9, #0          // x9  = fib(i)
        mov     x10, #1         // x10 = fib(i + 1)
        cbz     x0, 2f          // compare-and-branch-if-zero, in one instruction
1:      add     x11, x9, x10
        mov     x9, x10
        mov     x10, x11
        subs    x0, x0, #1      // subtract and set flags
        b.ne    1b
2:      mov     x0, x9
        ret                     // branch to x30

// void bubble_sort(long *a, long n)
        .globl  bubble_sort
bubble_sort:
        subs    x1, x1, #1      // x1 = number of passes
        b.le    4f
1:      mov     x9, x0          // x9 = &a[j]
        mov     x10, x1         // x10 = comparisons left
2:      ldp     x11, x12, [x9]  // load PAIR: x11 = a[j], x12 = a[j + 1]
        cmp     x11, x12
        b.le    3f
        stp     x12, x11, [x9]  // store the pair swapped
3:      add     x9, x9, #8
        subs    x10, x10, #1
        b.ne    2b
        subs    x1, x1, #1
        b.ne    1b
4:      ret

// void str_reverse(char *s)
        .globl  str_reverse
str_reverse:
        mov     x9, x0
1:      ldrb    w10, [x9], #1   // post-index: load, then x9 += 1
        cbnz    w10, 1b
        sub     x9, x9, #2      // back up over the NUL to the last character
2:      cmp     x0, x9
        b.hs    3f              // unsigned >=: pointers met
        ldrb    w10, [x0]
        ldrb    w11, [x9]
        strb    w11, [x0], #1   // store, then x0 += 1
        strb    w10, [x9], #-1  // store, then x9 -= 1
        b       2b
3:      ret
