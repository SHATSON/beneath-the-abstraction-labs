; isr.asm - one entry stub per interrupt vector, and the common path into C.
; The CPU pushes SS, RSP, RFLAGS, CS, RIP (and for some exceptions an error code).
; Each stub makes the frame uniform (a dummy error code where the CPU pushes none),
; pushes its vector number, and jumps to isr_common.
bits 64
extern interrupt_dispatch
global isr_table

%macro ISR_NOERR 1
isr%1:
    push 0
    push %1
    jmp isr_common
%endmacro
%macro ISR_ERR 1
isr%1:
    push %1                     ; the CPU already pushed an error code
    jmp isr_common
%endmacro

section .text
isr_common:
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    cld                         ; the C ABI requires the direction flag clear
    mov rdi, rsp                ; argument: pointer to struct regs
    call interrupt_dispatch     ; returns the frame to resume: maybe another thread's
    mov rsp, rax
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    add rsp, 16                 ; drop vector and error code
    iretq

; vectors 8, 10-14, 17, 21, 29, 30 push an error code
%assign i 0
%rep 256
%if i == 8 || (i >= 10 && i <= 14) || i == 17 || i == 21 || i == 29 || i == 30
    ISR_ERR i
%else
    ISR_NOERR i
%endif
%assign i i+1
%endrep

section .rodata
isr_table:
%assign i 0
%rep 256
    dq isr %+ i
%assign i i+1
%endrep
