; switch.asm - the heart of every coroutine, green thread and kernel
; scheduler: save one stack, load another.
; Build: nasm -f elf64 switch.asm -o switch.o
        global  ctx_switch

        section .text

; void ctx_switch(void **save_sp, void *load_sp)
;   rdi = where to store the current stack pointer
;   rsi = the stack pointer to resume
; Only the callee-saved registers need saving: the C compiler already
; assumes every other register is destroyed by a call.
ctx_switch:
        push    rbp
        push    rbx
        push    r12
        push    r13
        push    r14
        push    r15
        mov     [rdi], rsp              ; park this stack
        mov     rsp, rsi                ; ... and switch to the other one
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        pop     rbx
        pop     rbp
        ret                             ; "returns" into the other context

        section .note.GNU-stack noalloc noexec nowrite progbits  ; non-executable stack
