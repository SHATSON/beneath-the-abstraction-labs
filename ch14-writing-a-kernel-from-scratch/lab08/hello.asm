; hello.asm - the first user program: two system calls, nothing else.
; Loaded at 0x400000 as raw bytes; runs in ring 3.
bits 64
org 0x400000
SYS_EXIT  equ 0
SYS_WRITE equ 1

start:
    mov rax, SYS_WRITE
    mov rdi, 1                  ; fd 1: the console
    lea rsi, [rel msg]
    mov rdx, msg_len
    int 0x80
    mov rdi, rax                ; exit status = bytes written
    mov rax, SYS_EXIT
    int 0x80
    jmp $                       ; not reached

msg: db "hello from ring 3", 10
msg_len equ $ - msg
