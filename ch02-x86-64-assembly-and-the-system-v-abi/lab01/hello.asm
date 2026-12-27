; hello.asm - print a line and exit using raw Linux system calls. No libc.
; Build: nasm -f elf64 hello.asm -o hello.o && ld -o hello hello.o
        global  _start

        section .rodata
msg:    db      "Hello from beneath the abstraction!", 10
len:    equ     $ - msg                 ; assemble-time constant: bytes in msg

        section .text
_start:
        mov     eax, 1                  ; rax = syscall number 1 (write)
        mov     edi, 1                  ; rdi = arg 1: file descriptor 1 (stdout)
        lea     rsi, [rel msg]          ; rsi = arg 2: address of the bytes
        mov     edx, len                ; rdx = arg 3: how many bytes
        syscall                         ; rax <- bytes written, or -errno

        mov     eax, 60                 ; rax = syscall number 60 (exit)
        xor     edi, edi                ; rdi = exit status 0
        syscall                         ; does not return

        section .note.GNU-stack noalloc noexec nowrite progbits  ; non-executable stack
