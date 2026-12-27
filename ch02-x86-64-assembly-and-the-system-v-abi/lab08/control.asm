; control.asm - a switch statement as a jump table, and a recursive function.
; Build: nasm -f elf64 control.asm -o control.o
        global  calc, fib

        section .text

; long calc(unsigned op, long a, long b)
;   op 0: a + b   1: a - b   2: a * b   3: a & b   4: a | b   other: 0
;   edi = op, rsi = a, rdx = b
calc:
        mov     edi, edi                ; zero-extend op: the ABI leaves the upper
                                        ; 32 bits of rdi undefined for an int argument
        cmp     edi, 4
        ja      .default                ; unsigned compare also rejects "negative" ops
        lea     rcx, [rel .table]
        movsxd  rax, dword [rcx + rdi*4] ; load a 32-bit offset from the table
        add     rax, rcx                ; turn the offset into an address
        jmp     rax                     ; indirect jump to the case
.add:   lea     rax, [rsi + rdx]
        ret
.sub:   mov     rax, rsi
        sub     rax, rdx
        ret
.mul:   mov     rax, rsi
        imul    rax, rdx
        ret
.and:   mov     rax, rsi
        and     rax, rdx
        ret
.or:    mov     rax, rsi
        or      rax, rdx
        ret
.default:
        xor     eax, eax
        ret

        section .rodata
        align   4
; Offsets relative to the table itself, not absolute addresses, so the code
; works at any load address (position-independent, like GCC's output).
.table: dd      .add - .table
        dd      .sub - .table
        dd      .mul - .table
        dd      .and - .table
        dd      .or  - .table

        section .text
; long fib(long n): naive recursion, fib(0) = 0, fib(1) = 1.
;   Values that must survive a call go in callee-saved registers,
;   which we save on entry and restore on exit.
fib:
        cmp     rdi, 1
        jg      .recurse
        mov     rax, rdi                ; fib(0) = 0, fib(1) = 1
        ret
.recurse:
        push    rbx                     ; saves rbx; rsp % 16 is now 0
        push    r12                     ; rsp % 16 is now 8 ...
        sub     rsp, 8                  ; ... so pad to keep calls aligned
        mov     rbx, rdi                ; rbx = n (survives the calls)
        lea     rdi, [rbx - 1]
        call    fib
        mov     r12, rax                ; r12 = fib(n - 1)
        lea     rdi, [rbx - 2]
        call    fib
        add     rax, r12                ; fib(n - 1) + fib(n - 2)
        add     rsp, 8
        pop     r12
        pop     rbx
        ret

        section .note.GNU-stack noalloc noexec nowrite progbits  ; non-executable stack
