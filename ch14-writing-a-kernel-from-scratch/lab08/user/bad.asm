; bad.asm - three things a user program must not be able to do.
bits 64
org 0x400000
    mov rax, 1                  ; write(1, <kernel address>, 16): the kernel must refuse
    mov rdi, 1
    mov rsi, 0xffffffff80001000
    mov rdx, 16
    int 0x80
    mov rbx, rax                ; keep the result
    test rbx, rbx
    jns .skip                   ; only report a negative (error) result
    mov rax, 1                  ; report it: write(1, msg, len)
    mov rdi, 1
    lea rsi, [rel msg]
    mov rdx, msg_len
    int 0x80
.skip:
    mov rax, [0xffffffff80001000]   ; read kernel memory directly: page fault
    cli                         ; not reached
msg: db "write() with a kernel pointer was refused", 10
msg_len equ $ - msg
