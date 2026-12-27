; abi.asm - assembly functions that follow the System V AMD64 ABI.
; Build: nasm -f elf64 abi.asm -o abi.o
;        nasm -f elf64 -DBROKEN abi.asm -o abi_broken.o
        global  sum_array, apply_twice

        section .text

; long sum_array(const long *a, size_t n)
;   rdi = a, rsi = n; result in rax. A leaf function: it calls nothing,
;   so it may use the caller-saved registers freely and needs no frame.
sum_array:
        xor     eax, eax                ; sum = 0 (writing eax zeroes all of rax)
        test    rsi, rsi
        jz      .done                   ; n == 0
.loop:
        add     rax, [rdi]              ; sum += *a
        add     rdi, 8                  ; a++  (8 bytes per long)
        dec     rsi
        jnz     .loop
.done:
        ret

; long apply_twice(long (*f)(long), long x)  returns f(f(x))
;   This function CALLS other code, so two ABI rules apply:
;   1. f must survive the first call, so it lives in rbx, a callee-saved
;      register, and we must restore rbx before returning.
;   2. rsp must be 16-byte aligned at every call instruction. On entry
;      rsp % 16 == 8 (the call pushed an 8-byte return address); one push
;      makes it 0 again.
apply_twice:
%ifdef BROKEN
        push    rbx                     ; two pushes: 16 bytes, rsp % 16 stays 8
        push    rbx
%else
        push    rbx                     ; save rbx; also realigns rsp to 16
%endif
        mov     rbx, rdi                ; rbx = f
        mov     rdi, rsi                ; first argument = x
        call    rbx                     ; rax = f(x)
        mov     rdi, rax
        call    rbx                     ; rax = f(f(x))
%ifdef BROKEN
        pop     rbx
%endif
        pop     rbx
        ret

        section .note.GNU-stack noalloc noexec nowrite progbits  ; non-executable stack
