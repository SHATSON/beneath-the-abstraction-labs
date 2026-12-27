; modes.asm - real mode -> 32-bit protected mode -> 64-bit long mode, in one boot sector.
; Output goes straight to the first serial port (COM1, I/O port 0x3F8), because
; once we leave real mode the BIOS services are gone.
        bits 16
        org 0x7c00

COM1    equ 0x3f8
PML4    equ 0x1000              ; page tables live in free low memory:
PDPT    equ 0x2000              ;   PML4 -> PDPT -> PD, 3 pages
PD      equ 0x3000

start:  cli
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7c00
        mov si, m_real
        call puts16

        in al, 0x92             ; enable the A20 line ("fast A20" via port 0x92)
        or al, 2
        out 0x92, al

        lgdt [gdt_desc]         ; load the GDT
        mov eax, cr0
        or eax, 1               ; CR0.PE = 1: protected mode
        mov cr0, eax
        jmp 0x08:pm32           ; far jump loads CS with the 32-bit code segment

puts16: lodsb                   ; real mode: print DS:SI to COM1 by polling the UART
        test al, al
        jz .r
        mov dx, COM1 + 5
.w:     mov ah, al
        in al, dx
        test al, 0x20           ; line status: transmit holding register empty?
        mov al, ah
        jz .w
        mov dx, COM1
        out dx, al
        jmp puts16
.r:     ret

        bits 32
pm32:   mov ax, 0x10            ; flat 4 GiB data segment
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov esp, 0x7c00
        mov esi, m_prot
        call puts32

        mov edi, PML4           ; build identity-mapped page tables for the first 1 GiB
        xor eax, eax
        mov ecx, 3 * 4096 / 4
        rep stosd               ; clear the three tables
        mov dword [PML4], PDPT | 3          ; present + writable
        mov dword [PDPT], PD | 3
        mov edi, PD
        mov eax, 0x83                       ; present + writable + 2 MiB page (PS)
        mov ecx, 512
.pd:    mov [edi], eax
        add eax, 0x200000
        add edi, 8
        loop .pd

        mov eax, cr4
        or eax, 1 << 5          ; CR4.PAE
        mov cr4, eax
        mov eax, PML4
        mov cr3, eax            ; CR3 = top-level page table
        mov ecx, 0xc0000080     ; EFER MSR
        rdmsr
        or eax, 1 << 8          ; EFER.LME: long mode enable
        wrmsr
        mov eax, cr0
        or eax, 1 << 31         ; CR0.PG: paging on -> long mode becomes active
        mov cr0, eax
        jmp 0x18:lm64           ; far jump into a 64-bit code segment (L=1)

puts32: lodsb
        test al, al
        jz .r
        mov dx, COM1 + 5
        mov ah, al
.w:     in al, dx
        test al, 0x20
        jz .w
        mov al, ah
        mov dx, COM1
        out dx, al
        jmp puts32
.r:     ret

        bits 64
lm64:   mov rsi, m_long
        call puts32_64
        mov rax, 0x0123456789abcdef ; a 64-bit value: impossible in the earlier modes
        mov rbx, rax
        mov ecx, 16
.hex:   rol rbx, 4              ; print RBX as 16 hex digits
        mov al, bl
        and al, 0x0f
        add al, '0'
        cmp al, '9'
        jbe .p
        add al, 7
.p:     mov dx, COM1
        out dx, al
        loop .hex
        mov rsi, m_end
        call puts32_64
.halt:  hlt
        jmp .halt

puts32_64:                      ; same polling loop, 64-bit encoding
        lodsb
        test al, al
        jz .r
        mov ah, al
        mov dx, COM1 + 5
.w:     in al, dx
        test al, 0x20
        jz .w
        mov al, ah
        mov dx, COM1
        out dx, al
        jmp puts32_64
.r:     ret

        align 8
gdt:    dq 0                                ; 0x00: null descriptor
        dq 0x00cf9a000000ffff               ; 0x08: 32-bit code, base 0, limit 4 GiB
        dq 0x00cf92000000ffff               ; 0x10: data, base 0, limit 4 GiB
        dq 0x00af9a000000ffff               ; 0x18: 64-bit code (L=1, D=0)
gdt_desc:
        dw gdt_desc - gdt - 1
        dd gdt

m_real: db "[16] real mode: BIOS loaded us at 0x7C00", 13, 10, 0
m_prot: db "[32] protected mode: flat segments, no BIOS", 13, 10, 0
m_long: db "[64] long mode: paging on, RAX = 0x", 0
m_end:  db 13, 10, 0

        times 510 - ($ - $$) db 0
        dw 0xaa55
