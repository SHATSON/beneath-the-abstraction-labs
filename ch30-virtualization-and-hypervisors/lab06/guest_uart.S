/* guest_uart.S - a 64-bit guest that drives a 16550 UART the way a real driver does: wait for
 * "transmitter empty" (LSR bit 5) before each byte, wait for "data ready" (LSR bit 0) before
 * reading. It prints a prompt, reads a line, echoes it in upper case, and halts. */
    .code64
    .set COM1, 0x3f8
    .set LSR, COM1 + 5
    .globl _start
_start:
    mov  $0x80, %al ; mov $COM1+3, %dx ; out %al, %dx     /* LCR: DLAB=1, to set the divisor */
    mov  $1, %al    ; mov $COM1, %dx   ; out %al, %dx     /* divisor 1 = 115200 baud */
    mov  $0x03, %al ; mov $COM1+3, %dx ; out %al, %dx     /* LCR: 8 data bits, no parity, DLAB=0 */
    lea  prompt(%rip), %rsi
    call puts
    xor  %rbx, %rbx                 /* RBX = characters read */
read:
    mov  $LSR, %dx
1:  in   %dx, %al                   /* poll until a byte has arrived */
    test $1, %al
    jz   1b
    mov  $COM1, %dx
    in   %dx, %al
    cmp  $'a', %al                  /* upper-case a..z */
    jb   2f
    cmp  $'z', %al
    ja   2f
    sub  $32, %al
2:  inc  %rbx
    call putc
    cmp  $'\n', %al
    jne  read
    lea  bye(%rip), %rsi
    call puts
    hlt
putc:                               /* AL = byte; preserves AL */
    mov  %al, %ah
    mov  $LSR, %dx
1:  in   %dx, %al
    test $0x20, %al                 /* transmitter holding register empty? */
    jz   1b
    mov  %ah, %al
    mov  $COM1, %dx
    out  %al, %dx
    ret
puts:                               /* RSI = NUL-terminated string */
    lodsb
    test %al, %al
    jz   1f
    call putc
    jmp  puts
1:  ret
prompt: .asciz "guest> type a line: "
bye:    .asciz "guest> done\n"
