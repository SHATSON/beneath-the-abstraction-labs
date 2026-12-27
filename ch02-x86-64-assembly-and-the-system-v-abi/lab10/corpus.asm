; corpus.asm - instructions for testing tinydis against Capstone.
; Build: nasm -f bin corpus.asm -o corpus.bin
        bits    64
        org     0x1000
start:
        push    rbp
        push    r12
        mov     rbp, rsp
        sub     rsp, 0x18
        mov     [rbp - 8], rdi
        mov     eax, [rbp - 0x14]
        mov     rax, [rsp + 8]
        mov     r9, [r12 + r13*8 + 0x40]
        mov     ecx, [rax + rbx]
        mov     rdx, [rel start]
        lea     rax, [rdi + rcx*4]
        lea     r10, [rsp + 0x100]
        lea     rsi, [rel start]
        add     rax, rbx
        add     eax, [rsi]
        sub     r8, r9
        sub     rcx, [rdx + 16]
        xor     eax, eax
        xor     r11d, r11d
        cmp     rdi, rsi
        test    eax, eax
        test    r15, r15
        and     rsp, -16
        add     ecx, 1
        cmp     dword [rbx + 4], 100
        or      rax, 0x12345
        mov     dword [rdi], 7
        mov     qword [rsp + 8], -1
        mov     eax, 60
        mov     r15d, 0xdeadbeef
        mov     rax, 0x1122334455667788
        call    start
        call    rax
        call    [rbx + 8]
        jmp     r11
        je      start
        jne     .fwd
        jl      start + 0x200
        jg      .fwd
.fwd:   jmp     .fwd
        jmp     start
        movaps  xmm0, xmm1              ; SSE: not supported by tinydis
        syscall
        nop
        leave
        int3
        pop     r12
        pop     rbp
        ret
