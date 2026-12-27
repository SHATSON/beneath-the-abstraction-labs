/* vmm.c - four-level page tables: build our own, switch to them, map and unmap pages */
#include "io.h"
#include "kernel.h"
#include "limine.h"
#include "vmm.h"

extern volatile struct limine_memmap_request memmap_request;
extern volatile struct limine_executable_address_request kaddr_request;
extern char __text_start[], __text_end[], __rodata_start[], __rodata_end[], __data_start[], __data_end[];

uint64_t kernel_pml4;                   /* physical address of the kernel's top-level table */

#define IDX(v, level) (((v) >> (12 + 9 * (level))) & 0x1ff)   /* level 3 = PML4 ... 0 = PT */
#define ADDR_MASK 0x000ffffffffff000ULL

/* Walk down from the PML4 to the page table entry for v, creating tables if asked. */
static uint64_t *walk(uint64_t pml4, uint64_t v, bool create)
{
    uint64_t *table = P2V(pml4);
    for (int level = 3; level > 0; level--) {
        uint64_t *e = &table[IDX(v, level)];
        if (!(*e & PTE_P)) {
            if (!create) return NULL;
            uint64_t t = pmm_alloc();
            if (!t) panic("vmm: out of memory for page tables");
            /* Intermediate entries are permissive; the leaf entry decides. */
            *e = t | PTE_P | PTE_W | (v < 0x800000000000 ? PTE_U : 0);
        }
        table = P2V(*e & ADDR_MASK);
    }
    return &table[IDX(v, 0)];
}

void vmm_map(uint64_t pml4, uint64_t v, uint64_t phys, uint64_t flags)
{
    uint64_t *pte = walk(pml4, v, true);
    *pte = (phys & ADDR_MASK) | flags | PTE_P;
    __asm__ volatile("invlpg (%0)" : : "r"(v) : "memory");   /* drop any stale TLB entry */
}

uint64_t vmm_unmap(uint64_t pml4, uint64_t v)                 /* returns the physical page, or 0 */
{
    uint64_t *pte = walk(pml4, v, false);
    if (!pte || !(*pte & PTE_P)) return 0;
    uint64_t phys = *pte & ADDR_MASK;
    *pte = 0;
    __asm__ volatile("invlpg (%0)" : : "r"(v) : "memory");
    return phys;
}

uint64_t vmm_translate(uint64_t pml4, uint64_t v, uint64_t *flags)   /* -1 if unmapped */
{
    uint64_t *pte = walk(pml4, v, false);
    if (!pte || !(*pte & PTE_P)) return (uint64_t)-1;
    if (flags) *flags = *pte & ~ADDR_MASK;
    return (*pte & ADDR_MASK) | (v & 0xfff);
}

static void map_range(uint64_t v, uint64_t phys, uint64_t len, uint64_t flags)
{
    for (uint64_t off = 0; off < len; off += PAGE_SIZE) vmm_map(kernel_pml4, v + off, phys + off, flags);
}

void vmm_init(void)
{
    wrmsr(0xc0000080, rdmsr(0xc0000080) | (1 << 11));      /* EFER.NXE: allow the NX bit */
    kernel_pml4 = pmm_alloc();

    /* 1. The kernel image, section by section, with the least permission each needs. */
    uint64_t vbase = kaddr_request.response->virtual_base, pbase = kaddr_request.response->physical_base;
#define SEC(s, e, f) map_range((uint64_t)s, (uint64_t)s - vbase + pbase, (uint64_t)e - (uint64_t)s, f)
    SEC(vbase, __text_start, PTE_NX);                      /* Limine requests */
    SEC(__text_start, __text_end, 0);                      /* code: read + execute */
    SEC(__rodata_start, __rodata_end, PTE_NX);             /* read only */
    SEC(__data_start, ALIGN_UP((uint64_t)__data_end, PAGE_SIZE), PTE_W | PTE_NX);
    kprintf("vmm: kernel .text %p-%p r-x, .rodata %p-%p r--, .data/.bss %p-%p rw-\n",
            __text_start, __text_end, __rodata_start, __rodata_end, __data_start, __data_end);

    /* 2. The direct map: every piece of RAM and the framebuffer at phys + hhdm, no execute. */
    struct limine_memmap_response *mm = memmap_request.response;
    uint64_t mapped = 0;
    for (uint64_t i = 0; i < mm->entry_count; i++) {
        struct limine_memmap_entry *e = mm->entries[i];
        if (e->type == LIMINE_MEMMAP_RESERVED || e->type == LIMINE_MEMMAP_BAD_MEMORY) continue;
        uint64_t start = ALIGN_DOWN(e->base, PAGE_SIZE), end = ALIGN_UP(e->base + e->length, PAGE_SIZE);
        map_range(start + hhdm, start, end - start, PTE_W | PTE_NX);
        mapped += end - start;
    }
    kprintf("vmm: direct map of %lu MiB at %lx, %lu frames left\n", mapped >> 20, hhdm, pmm_free_count());

    write_cr3(kernel_pml4);
    kprintf("vmm: switched to our page tables, CR3 = %lx\n", read_cr3());
}

/* A new address space shares the kernel half (PML4 entries 256-511) with every other. */
uint64_t vmm_new_space(void)
{
    uint64_t p = pmm_alloc();
    memcpy((uint64_t *)P2V(p) + 256, (uint64_t *)P2V(kernel_pml4) + 256, 256 * 8);
    return p;
}
