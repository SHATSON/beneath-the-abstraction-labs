/* elf.c - load a static ELF64 executable into a new process */
#include "kernel.h"
#include "process.h"
#include "vmm.h"

struct elf64_ehdr {
    uint8_t ident[16]; uint16_t type, machine; uint32_t version;
    uint64_t entry, phoff, shoff; uint32_t flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};
struct elf64_phdr {
    uint32_t type, flags; uint64_t offset, vaddr, paddr, filesz, memsz, align;
};
#define PT_LOAD 1
#define PF_X 1
#define PF_W 2

/* Returns NULL and an error string if the image is not something we can run. */
struct process *elf_load(const char *name, const uint8_t *img, uint64_t size, const char **err)
{
    const struct elf64_ehdr *eh = (const void *)img;
    if (size < sizeof *eh || memcmp(eh->ident, "\x7f" "ELF", 4)) { *err = "not an ELF file"; return NULL; }
    if (eh->ident[4] != 2 || eh->machine != 62 || eh->type != 2) { *err = "not an x86-64 executable"; return NULL; }
    if (eh->phoff + (uint64_t)eh->phnum * sizeof(struct elf64_phdr) > size) { *err = "truncated"; return NULL; }

    struct process *p = process_alloc(name);
    const struct elf64_phdr *ph = (const void *)(img + eh->phoff);
    for (int i = 0; i < eh->phnum; i++) {
        if (ph[i].type != PT_LOAD) continue;
        if (ph[i].vaddr + ph[i].memsz > 0x0000800000000000ULL || ph[i].offset + ph[i].filesz > size) {
            *err = "segment outside user space or file"; process_free(p); return NULL;
        }
        uint64_t flags = PTE_U | ((ph[i].flags & PF_W) ? PTE_W : 0) | ((ph[i].flags & PF_X) ? 0 : PTE_NX);
        for (uint64_t v = ALIGN_DOWN(ph[i].vaddr, PAGE_SIZE); v < ph[i].vaddr + ph[i].memsz; v += PAGE_SIZE) {
            uint64_t frame = pmm_alloc();                      /* zero-filled: .bss comes free */
            vmm_map(p->pml4, v, frame, flags);
            /* copy the part of this page that comes from the file */
            uint64_t lo = v > ph[i].vaddr ? v : ph[i].vaddr;
            uint64_t hi = v + PAGE_SIZE < ph[i].vaddr + ph[i].filesz ? v + PAGE_SIZE : ph[i].vaddr + ph[i].filesz;
            if (lo < hi) memcpy((uint8_t *)P2V(frame) + (lo - v), img + ph[i].offset + (lo - ph[i].vaddr), hi - lo);
        }
        uint64_t end = ALIGN_UP(ph[i].vaddr + ph[i].memsz, PAGE_SIZE);
        if (end > p->brk) p->brk = end;                        /* the heap starts after the last segment */
    }
    p->entry = eh->entry;
    return p;
}
