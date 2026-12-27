; branchy.asm - the same loop with a conditional branch and with cmov.
; Build: nasm -f elf64 branchy.asm -o branchy.o
        global  sum_ge_branch, sum_ge_cmov

        section .text

; uint64_t sum_ge_*(const uint8_t *a, size_t n, unsigned t)
;   returns the sum of all a[i] >= t.   rdi = a, rsi = n, edx = t

sum_ge_branch:
        xor     eax, eax                ; sum = 0
        xor     ecx, ecx                ; i = 0
.loop:
        cmp     rcx, rsi
        jae     .done
        movzx   r8d, byte [rdi + rcx]   ; r8 = a[i]
        inc     rcx
        cmp     r8d, edx
        jb      .loop                   ; a[i] < t: skip (data-dependent branch!)
        add     rax, r8
        jmp     .loop
.done:
        ret

sum_ge_cmov:
        xor     eax, eax
        xor     ecx, ecx
        xor     r9d, r9d                ; r9 = 0, the value to add when skipping
.loop:
        cmp     rcx, rsi
        jae     .done
        movzx   r8d, byte [rdi + rcx]
        inc     rcx
        cmp     r8d, edx
        cmovb   r8d, r9d                ; if a[i] < t then r8 = 0  (no branch)
        add     rax, r8
        jmp     .loop
.done:
        ret

        section .note.GNU-stack noalloc noexec nowrite progbits  ; non-executable stack
