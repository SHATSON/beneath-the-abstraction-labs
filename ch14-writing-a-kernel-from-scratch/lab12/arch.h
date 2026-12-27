/* arch.h - CPU structures: the saved register frame, GDT/IDT setup, interrupt registration */
#pragma once
#include <stdint.h>

/* The order matches the pushes in isr.asm: the stub pushes the general registers on top
 * of what the CPU pushed (error code, RIP, CS, RFLAGS, RSP, SS). */
struct regs {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vector, error;
    uint64_t rip, cs, rflags, rsp, ss;
};

#define KCODE 0x08
#define KDATA 0x10
#define UDATA (0x18 | 3)
#define UCODE (0x20 | 3)
#define TSS_SEL 0x28

typedef struct regs *(*irq_handler_t)(struct regs *r);

void gdt_init(void);
void gdt_init_cpu(int id);
void tss_set_kernel_stack(uint64_t rsp0);
void idt_init(void);
void idt_load(void);
void irq_register(int vector, irq_handler_t h);
