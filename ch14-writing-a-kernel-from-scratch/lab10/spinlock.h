/* spinlock.h - a test-and-set lock that also disables interrupts while held */
#pragma once
#include <stdint.h>

typedef struct { volatile int locked; uint64_t saved_flags; } spinlock_t;

static inline void spin_lock(spinlock_t *l)
{
    uint64_t flags;
    __asm__ volatile("pushfq; pop %0; cli" : "=r"(flags) : : "memory");
    while (__atomic_exchange_n(&l->locked, 1, __ATOMIC_ACQUIRE))
        while (l->locked) __asm__ volatile("pause");
    l->saved_flags = flags;
}

static inline void spin_unlock(spinlock_t *l)
{
    uint64_t flags = l->saved_flags;
    __atomic_store_n(&l->locked, 0, __ATOMIC_RELEASE);
    if (flags & 0x200) __asm__ volatile("sti" : : : "memory");   /* restore IF */
}
