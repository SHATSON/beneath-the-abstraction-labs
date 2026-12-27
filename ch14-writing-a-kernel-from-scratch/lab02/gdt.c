/* gdt.c - the Global Descriptor Table and the Task State Segment */
#include "arch.h"
#include "kernel.h"

struct __attribute__((packed)) tss {
    uint32_t reserved0;
    uint64_t rsp0, rsp1, rsp2;       /* stack for interrupts that arrive in user mode */
    uint64_t reserved1;
    uint64_t ist[7];                 /* dedicated stacks for selected interrupts */
    uint64_t reserved2;
    uint16_t reserved3, iomap_base;
};

static struct tss tss;
static uint8_t df_stack[8192] __attribute__((aligned(16)));   /* IST1: double faults */

/* Segments are almost meaningless in long mode: base and limit are ignored for code and data.
 * What remains is the type, the privilege level (DPL) and the L (64-bit) flag. */
static uint64_t gdt[7] = {
    0,                               /* 0x00 null */
    0x00af9a000000ffff,              /* 0x08 kernel code: present, DPL 0, executable, L=1 */
    0x00cf92000000ffff,              /* 0x10 kernel data: present, DPL 0, writable */
    0x00cff2000000ffff,              /* 0x18 user data:   DPL 3 */
    0x00affa000000ffff,              /* 0x20 user code:   DPL 3, L=1 */
    0, 0,                            /* 0x28 TSS: a 16-byte system descriptor, filled in below */
};

void tss_set_kernel_stack(uint64_t rsp0) { tss.rsp0 = rsp0; }

static void load(uint64_t *g, uint16_t size);

void gdt_init(void)
{
    uint64_t base = (uint64_t)&tss, limit = sizeof tss - 1;
    gdt[5] = (limit & 0xffff) | ((base & 0xffffff) << 16) | (0x89ULL << 40) |   /* 0x89: present, 64-bit TSS */
             (((limit >> 16) & 0xf) << 48) | (((base >> 24) & 0xff) << 56);
    gdt[6] = base >> 32;
    tss.ist[0] = (uint64_t)df_stack + sizeof df_stack;
    tss.iomap_base = sizeof tss;     /* no I/O permission bitmap */
    load(gdt, sizeof gdt);
}

/* Lab 11: each extra CPU gets a copy of the GDT with its own TSS. */
void gdt_init_cpu(int id)
{
    struct tss *t = kmalloc(sizeof *t);
    uint64_t *g = kmalloc(sizeof gdt);
    uint8_t *ist = kmalloc(8192);
    memset(t, 0, sizeof *t);
    memcpy(g, gdt, sizeof gdt);
    t->ist[0] = (uint64_t)ist + 8192;
    t->iomap_base = sizeof *t;
    uint64_t base = (uint64_t)t, limit = sizeof *t - 1;
    g[5] = (limit & 0xffff) | ((base & 0xffffff) << 16) | (0x89ULL << 40) |
           (((limit >> 16) & 0xf) << 48) | (((base >> 24) & 0xff) << 56);
    g[6] = base >> 32;
    (void)id;
    load(g, sizeof gdt);
}

static void load(uint64_t *g, uint16_t size)
{
    struct __attribute__((packed)) { uint16_t limit; uint64_t base; } gdtr = { size - 1, (uint64_t)g };
    __asm__ volatile(
        "lgdt %0\n"
        "mov %1, %%ds\n mov %1, %%es\n mov %1, %%ss\n"
        "xor %%eax, %%eax\n mov %%ax, %%fs\n mov %%ax, %%gs\n"
        "pushq %2\n lea 1f(%%rip), %%rax\n pushq %%rax\n lretq\n"   /* reload CS with a far return */
        "1:\n"
        "ltr %w3\n"
        : : "m"(gdtr), "r"(KDATA), "i"(KCODE), "r"(TSS_SEL) : "rax", "memory");
}
