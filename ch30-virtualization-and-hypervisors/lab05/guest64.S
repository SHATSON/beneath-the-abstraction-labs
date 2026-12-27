/* guest64.S - 64-bit guest code for vmm64. The VMM starts us in long mode with paging on,
 * at guest physical (= virtual) address 0x100000. Print a message on port 0x3f8, then
 * compute 20! in a 64-bit register, read CR3 and CR4, and halt; the VMM reads RAX/RBX/RCX. */
    .code64
    .globl _start
_start:
    lea  msg(%rip), %rsi
    mov  $0x3f8, %dx
1:  lodsb                   /* AL = next byte; RSI++ */
    test %al, %al
    jz   2f
    out  %al, %dx
    jmp  1b
2:  mov  $1, %rax           /* RAX = 20!, which needs 62 bits */
    mov  $1, %rcx
3:  imul %rcx, %rax
    inc  %rcx
    cmp  $20, %rcx
    jbe  3b
    mov  %cr3, %rbx         /* RBX = page table root, as set by the VMM */
    mov  %cr4, %rcx         /* RCX = CR4: PAE must be on in long mode */
    hlt
msg: .asciz "Hello from 64-bit long mode, with paging on!\n"
