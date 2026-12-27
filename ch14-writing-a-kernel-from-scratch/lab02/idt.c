/* idt.c - the Interrupt Descriptor Table, interrupt dispatch, and exception diagnostics */
#include "arch.h"
#include "io.h"
#include "kernel.h"

struct __attribute__((packed)) idt_entry {
    uint16_t off0, sel;
    uint8_t ist, type;
    uint16_t off1;
    uint32_t off2, zero;
};

static struct idt_entry idt[256];
static irq_handler_t handlers[256];
extern const uint64_t isr_table[256];

static void set_gate(int v, uint64_t addr, int dpl, int ist)
{
    idt[v] = (struct idt_entry){
        .off0 = addr & 0xffff, .sel = KCODE, .ist = ist,
        .type = 0x8e | (dpl << 5),           /* present, 64-bit interrupt gate (IF cleared on entry) */
        .off1 = (addr >> 16) & 0xffff, .off2 = addr >> 32 };
}

void idt_load(void)
{
    struct __attribute__((packed)) { uint16_t limit; uint64_t base; } idtr = { sizeof idt - 1, (uint64_t)idt };
    __asm__ volatile("lidt %0" : : "m"(idtr));
}

void idt_init(void)
{
    for (int v = 0; v < 256; v++) set_gate(v, isr_table[v], 0, 0);
    set_gate(2, isr_table[2], 0, 1);         /* NMI and double fault run on their own stack (IST1) */
    set_gate(8, isr_table[8], 0, 1);
    set_gate(0x80, isr_table[0x80], 3, 0);   /* system calls: callable from ring 3 */
    idt_load();
}

void irq_register(int vector, irq_handler_t h) { handlers[vector] = h; }

static const char *exception_names[32] = {
    "Divide error", "Debug", "NMI", "Breakpoint", "Overflow", "BOUND range exceeded",
    "Invalid opcode", "Device not available", "Double fault", "Coprocessor segment overrun",
    "Invalid TSS", "Segment not present", "Stack-segment fault", "General protection fault",
    "Page fault", "Reserved", "x87 floating-point", "Alignment check", "Machine check",
    "SIMD floating-point", "Virtualization", "Control protection", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved", "Hypervisor injection", "VMM communication",
    "Security", "Reserved",
};

static void dump_regs(struct regs *r)
{
    kprintf("  RIP=%016lx  CS=%04lx  RFLAGS=%016lx  error=%lx\n", r->rip, r->cs, r->rflags, r->error);
    kprintf("  RSP=%016lx  SS=%04lx  CR2=%016lx  CR3=%016lx\n", r->rsp, r->ss, read_cr2(), read_cr3());
    kprintf("  RAX=%016lx RBX=%016lx RCX=%016lx RDX=%016lx\n", r->rax, r->rbx, r->rcx, r->rdx);
    kprintf("  RSI=%016lx RDI=%016lx RBP=%016lx R8 =%016lx\n", r->rsi, r->rdi, r->rbp, r->r8);
    kprintf("  R9 =%016lx R10=%016lx R11=%016lx R12=%016lx\n", r->r9, r->r10, r->r11, r->r12);
    kprintf("  R13=%016lx R14=%016lx R15=%016lx\n", r->r13, r->r14, r->r15);
}

static void backtrace(uint64_t rip, uint64_t rbp)
{
    kprintf("  backtrace: %lx", rip);
    for (int i = 0; i < 8 && rbp >= 0xffff800000000000 && (rbp & 7) == 0; i++) {
        uint64_t ret = ((uint64_t *)rbp)[1];
        if (ret < 0xffffffff80000000) break;            /* left the kernel image */
        kprintf(" %lx", ret);
        rbp = ((uint64_t *)rbp)[0];
    }
    kprintf("\n");
}

/* Faults in user mode kill the process (Lab 8); in the kernel they are fatal. */
__attribute__((weak)) struct regs *user_fault(struct regs *r) { (void)r; return NULL; }

static struct regs *exception(struct regs *r)
{
    if ((r->cs & 3) == 3) { struct regs *n = user_fault(r); if (n) return n; }
    kprintf("\n*** CPU exception %lu: %s\n", r->vector, exception_names[r->vector]);
    if (r->vector == 14) {
        uint64_t e = r->error;
        kprintf("  page fault at %016lx: %s, %s, %s mode%s%s\n", read_cr2(),
                (e & 1) ? "protection violation" : "page not present",
                (e & 2) ? "write" : "read", (e & 4) ? "user" : "kernel",
                (e & 8) ? ", reserved bit set" : "", (e & 16) ? ", instruction fetch" : "");
    } else if (r->vector == 13 && r->error) {
        kprintf("  selector error code: index %lu, %s\n", r->error >> 3, (r->error & 2) ? "IDT" : "GDT/LDT");
    }
    dump_regs(r);
    backtrace(r->rip, r->rbp);
    panic("unhandled exception in kernel mode");
}

struct regs *interrupt_dispatch(struct regs *r)
{
    if (handlers[r->vector]) return handlers[r->vector](r);
    if (r->vector < 32) return exception(r);
    kprintf("unexpected interrupt %lu\n", r->vector);
    return r;
}
