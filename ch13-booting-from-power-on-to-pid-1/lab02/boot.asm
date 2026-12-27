; boot.asm - a 512-byte boot sector that prints through the BIOS.
; The BIOS loads sector 0 of the disk to 0x7C00 and jumps to it in 16-bit real mode.
        bits 16
        org 0x7c00

start:
        cli
        xor ax, ax              ; segments start at 0: CS may be 0x07C0 or 0x0000,
        mov ds, ax              ; depending on the BIOS, so set DS/ES/SS ourselves
        mov es, ax
        mov ss, ax
        mov sp, 0x7c00          ; the stack grows down from just below our code
        sti
        mov [boot_drive], dl    ; the BIOS passes the boot drive number in DL

        mov si, msg
        call print
        mov al, [boot_drive]
        call print_hex8
        mov si, crlf
        call print

        int 0x12                ; BIOS: conventional memory size in KiB -> AX
        mov si, msg_mem
        call print
        mov bx, ax
        mov al, bh
        call print_hex8
        mov al, bl
        call print_hex8
        mov si, msg_kib
        call print

hang:   hlt
        jmp hang

; print the NUL-terminated string at DS:SI with BIOS teletype output (int 10h, AH=0Eh)
print:  pusha
.next:  lodsb
        test al, al
        jz .done
        mov ah, 0x0e
        mov bx, 0x0007          ; page 0, light grey
        int 0x10
        jmp .next
.done:  popa
        ret

; print AL as two hex digits
print_hex8:
        pusha
        mov cl, al
        shr al, 4
        call .digit
        mov al, cl
        and al, 0x0f
        call .digit
        popa
        ret
.digit: add al, '0'
        cmp al, '9'
        jbe .out
        add al, 7               ; 'A' - '9' - 1
.out:   mov ah, 0x0e
        mov bx, 0x0007
        int 0x10
        ret

msg:     db "Beneath the Abstraction: hello from the boot sector", 13, 10
         db "booted from BIOS drive 0x", 0
msg_mem: db "conventional memory: 0x", 0
msg_kib: db " KiB", 13, 10, 0
crlf:    db 13, 10, 0
boot_drive: db 0

        times 510 - ($ - $$) db 0   ; pad to 510 bytes...
        dw 0xaa55                   ; ...and end with the boot signature 55 AA
