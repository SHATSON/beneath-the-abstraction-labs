// A write hit a copy-on-write page at va. Give this page table a private,
// writable copy, or, if no one else maps the page any more, simply make it
// writable again. Returns the physical address now mapped at va, or 0 if va
// is not a COW page or memory ran out.
uint64
cowfault(pagetable_t pagetable, uint64 va)
{
  if (va >= MAXVA)
    return 0;
  va = PGROUNDDOWN(va);
  pte_t *pte = walk(pagetable, va, 0);
  if (pte == 0 || (*pte & PTE_V) == 0 || (*pte & PTE_U) == 0 || (*pte & PTE_COW) == 0)
    return 0;
  uint64 pa = PTE2PA(*pte);
  uint flags = (PTE_FLAGS(*pte) | PTE_W) & ~PTE_COW;

  if (kref_get((void *)pa) == 1) {      // the other sharer is gone: reuse in place
    *pte = PA2PTE(pa) | flags;
    __sync_fetch_and_add(&cow_reuses, 1);
    sfence_vma();
    return pa;
  }
  char *mem = kalloc();
  if (mem == 0)
    return 0;
  memmove(mem, (char *)pa, PGSIZE);
  *pte = PA2PTE((uint64)mem) | flags;
  sfence_vma();
  kfree((void *)pa);                    // drop our reference to the shared page
  __sync_fetch_and_add(&cow_copies, 1);
  return (uint64)mem;
}
