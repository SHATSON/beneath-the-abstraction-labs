/* vmm.h - page table entry bits and the virtual memory interface */
#pragma once
#include <stdint.h>

#define PTE_P  (1ULL << 0)     /* present */
#define PTE_W  (1ULL << 1)     /* writable */
#define PTE_U  (1ULL << 2)     /* user accessible */
#define PTE_NX (1ULL << 63)    /* no execute */

extern uint64_t kernel_pml4;
void vmm_init(void);
void vmm_map(uint64_t pml4, uint64_t v, uint64_t phys, uint64_t flags);
uint64_t vmm_unmap(uint64_t pml4, uint64_t v);
uint64_t vmm_translate(uint64_t pml4, uint64_t v, uint64_t *flags);
uint64_t vmm_new_space(void);
