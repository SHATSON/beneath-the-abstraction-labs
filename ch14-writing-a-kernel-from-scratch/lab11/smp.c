/* smp.c - start the other CPUs, give each its own per-CPU data, and race them */
#include "arch.h"
#include "io.h"
#include "kernel.h"
#include "limine.h"
#include "vmm.h"

extern volatile struct limine_mp_request mp_request;

struct cpu {
    struct cpu *self;                 /* so %gs:0 yields the struct's address */
    int id;
    uint32_t lapic_id;
    uint64_t work_done;               /* per-CPU counter: no sharing, no locks */
};

#define MAX_CPUS 16
static struct cpu cpus[MAX_CPUS];
static int ncpus;

static inline struct cpu *this_cpu(void)
{
    struct cpu *c;
    __asm__ volatile("mov %%gs:0, %0" : "=r"(c));
    return c;
}

static void set_cpu(struct cpu *c)
{
    c->self = c;
    wrmsr(0xc0000101, (uint64_t)c);   /* IA32_GS_BASE: %gs-relative accesses now hit *c */
}

/* ---- the experiment: every CPU adds to shared counters at the same moment ---- */
#define ITER 1000000
static volatile uint64_t plain_counter;
static uint64_t atomic_counter;
static volatile int ready, go, done;

static void race(void)
{
    __atomic_fetch_add(&ready, 1, __ATOMIC_SEQ_CST);
    while (!go) __asm__ volatile("pause");            /* start together */
    for (int i = 0; i < ITER; i++) plain_counter++;   /* load, add, store: not atomic */
    for (int i = 0; i < ITER; i++) __atomic_fetch_add(&atomic_counter, 1, __ATOMIC_RELAXED);   /* lock add */
    for (int i = 0; i < ITER; i++) this_cpu()->work_done++;                                   /* private */
    __atomic_fetch_add(&done, 1, __ATOMIC_SEQ_CST);
}

static void ap_main(struct limine_mp_info *info)
{
    struct cpu *c = (struct cpu *)info->extra_argument;
    write_cr3(kernel_pml4);           /* leave the boot loader's page tables */
    wrmsr(0xc0000080, rdmsr(0xc0000080) | (1 << 11));   /* NXE is per CPU too */
    gdt_init_cpu(c->id);              /* own GDT and TSS: a TSS can be loaded on one CPU only */
    idt_load();                       /* the IDT is shared */
    set_cpu(c);
    kprintf("cpu %d (LAPIC %u) online, %%gs:0 = %p\n", this_cpu()->id, this_cpu()->lapic_id, this_cpu()->self);
    race();
    halt_forever();                   /* no timer on the APs yet: see the exercises */
}

void smp_init(void)
{
    struct limine_mp_response *mp = mp_request.response;
    ncpus = mp ? (int)mp->cpu_count : 1;
    if (ncpus > MAX_CPUS) ncpus = MAX_CPUS;
    kprintf("smp: %d CPU(s), BSP LAPIC %u\n", ncpus, mp ? mp->bsp_lapic_id : 0);
    for (int i = 0; i < ncpus; i++) {
        cpus[i].id = i;
        cpus[i].lapic_id = mp ? mp->cpus[i]->lapic_id : 0;
        if (mp && mp->cpus[i]->lapic_id == mp->bsp_lapic_id) set_cpu(&cpus[i]);
    }
    if (ncpus == 1) return;
    for (int i = 0; i < ncpus; i++) {
        if (mp->cpus[i]->lapic_id == mp->bsp_lapic_id) continue;
        mp->cpus[i]->extra_argument = (uint64_t)&cpus[i];
        __atomic_store_n(&mp->cpus[i]->goto_address, ap_main, __ATOMIC_SEQ_CST);   /* wakes it */
    }
    uint64_t t0 = ticks;
    while (ready < ncpus - 1 && ticks - t0 < 300) hlt();      /* all APs at the start line */
    __atomic_fetch_add(&ready, 1, __ATOMIC_SEQ_CST);
    go = 1;
    cli();                            /* the BSP races too, without interruptions */
    race();
    sti();
    while (done < ncpus && ticks - t0 < 3000) hlt();
    uint64_t expect = (uint64_t)ncpus * ITER, sum = 0;
    kprintf("smp: %d CPUs x %d increments each, expected %lu\n", ncpus, ITER, expect);
    kprintf("  plain counter++   : %lu (%lu updates lost)\n", plain_counter, expect - plain_counter);
    kprintf("  lock add (atomic) : %lu\n", atomic_counter);
    for (int i = 0; i < ncpus; i++) { kprintf("  cpu %d work_done   : %lu\n", i, cpus[i].work_done); sum += cpus[i].work_done; }
    kprintf("  per-CPU total     : %lu\n", sum);
}
