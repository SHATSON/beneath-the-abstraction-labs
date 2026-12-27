; vadd.asm - add two float arrays: scalar SSE, packed SSE and AVX2.
; Build: nasm -f elf64 vadd.asm -o vadd.o
; All three: void f(float *dst, const float *a, const float *b, size_t n)
;            rdi = dst, rsi = a, rdx = b, rcx = n
        global  vadd_scalar, vadd_sse, vadd_avx2

        section .text

vadd_scalar:                            ; 1 float per instruction
        xor     eax, eax
.loop:  cmp     rax, rcx
        jae     .done
        movss   xmm0, [rsi + rax*4]
        addss   xmm0, [rdx + rax*4]
        movss   [rdi + rax*4], xmm0
        inc     rax
        jmp     .loop
.done:  ret

vadd_sse:                               ; 4 floats per instruction
        xor     eax, eax
        mov     r8, rcx
        and     r8, -4                  ; r8 = n rounded down to a multiple of 4
.vec:   cmp     rax, r8
        jae     .tail
        movups  xmm0, [rsi + rax*4]     ; unaligned load of 4 floats
        movups  xmm1, [rdx + rax*4]
        addps   xmm0, xmm1
        movups  [rdi + rax*4], xmm0
        add     rax, 4
        jmp     .vec
.tail:  cmp     rax, rcx                ; the 0-3 leftover elements
        jae     .done
        movss   xmm0, [rsi + rax*4]
        addss   xmm0, [rdx + rax*4]
        movss   [rdi + rax*4], xmm0
        inc     rax
        jmp     .tail
.done:  ret

vadd_avx2:                              ; 8 floats per instruction
        xor     eax, eax
        mov     r8, rcx
        and     r8, -8
.vec:   cmp     rax, r8
        jae     .tail
        vmovups ymm0, [rsi + rax*4]
        vaddps  ymm0, ymm0, [rdx + rax*4]   ; AVX: 3 operands, memory source allowed
        vmovups [rdi + rax*4], ymm0
        add     rax, 8
        jmp     .vec
.tail:  cmp     rax, rcx
        jae     .done
        vmovss  xmm0, [rsi + rax*4]
        vaddss  xmm0, xmm0, [rdx + rax*4]
        vmovss  [rdi + rax*4], xmm0
        inc     rax
        jmp     .tail
.done:  vzeroupper                      ; avoid AVX-SSE transition penalties
        ret

        section .note.GNU-stack noalloc noexec nowrite progbits  ; non-executable stack
