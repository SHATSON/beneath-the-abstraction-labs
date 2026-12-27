; strfuncs.asm - strlen, memcpy and memset written by hand.
; Build: nasm -f elf64 strfuncs.asm -o strfuncs.o
        global  my_strlen_byte, my_strlen_sse2, my_memcpy, my_memset

        section .text

; size_t my_strlen_byte(const char *s): one byte per iteration.
my_strlen_byte:
        mov     rax, rdi
.loop:
        cmp     byte [rax], 0
        je      .done
        inc     rax
        jmp     .loop
.done:
        sub     rax, rdi                ; length = end - start
        ret

; size_t my_strlen_sse2(const char *s): 16 bytes per iteration.
; Uses only ALIGNED 16-byte loads. An aligned load never crosses a page
; boundary, so reading a few bytes before s or past the terminator can
; never fault, even though those bytes are not part of the string.
my_strlen_sse2:
        mov     rax, rdi
        mov     ecx, edi
        and     rax, -16                ; rax = s rounded down to 16
        and     ecx, 15                 ; ecx = how far s is into that block
        pxor    xmm0, xmm0              ; xmm0 = 16 zero bytes
        movdqa  xmm1, [rax]
        pcmpeqb xmm1, xmm0              ; byte i = 0xFF where the byte was 0
        pmovmskb edx, xmm1              ; bit i of edx = top bit of byte i
        shr     edx, cl                 ; ignore bytes before s
        test    edx, edx
        jnz     .in_first
.loop:
        add     rax, 16
        movdqa  xmm1, [rax]
        pcmpeqb xmm1, xmm0
        pmovmskb edx, xmm1
        test    edx, edx
        jz      .loop
        bsf     edx, edx                ; index of the first zero byte
        add     rax, rdx
        sub     rax, rdi
        ret
.in_first:
        bsf     eax, edx                ; already relative to s
        ret

; void *my_memcpy(void *dst, const void *src, size_t n)
; "rep movsb" copies rcx bytes from [rsi] to [rdi]. On CPUs with ERMSB
; (Ivy Bridge and later, Zen 3 and later) it is fast for large copies.
my_memcpy:
        mov     rax, rdi                ; memcpy returns dst
        mov     rcx, rdx
        rep movsb
        ret

; void *my_memset(void *dst, int c, size_t n)
my_memset:
        mov     r8, rdi                 ; save dst for the return value
        mov     eax, esi                ; stosb stores al
        mov     rcx, rdx
        rep stosb
        mov     rax, r8
        ret

        section .note.GNU-stack noalloc noexec nowrite progbits  ; non-executable stack
