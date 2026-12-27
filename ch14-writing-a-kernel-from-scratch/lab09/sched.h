/* sched.h - threads and the scheduler */
#pragma once
#include <stdint.h>
#include "arch.h"

enum tstate { T_READY, T_RUNNING, T_SLEEPING, T_BLOCKED, T_DEAD };

struct process;
struct thread {
    int tid;
    char name[16];
    enum tstate state;
    struct regs *frame;          /* saved registers, on this thread's kernel stack */
    uint8_t *kstack;             /* bottom of the kernel stack (kmalloc'd) */
    uint64_t kstack_top;
    uint64_t wake_tick;
    uint64_t ticks_run;
    int cpu;                     /* Lab 11: CPU it last ran on */
    struct process *proc;        /* NULL for kernel threads (Lab 8) */
    struct thread *next;         /* run queue / all-threads list */
};

#define KSTACK_SIZE 16384
void sched_init(void);
struct thread *thread_create(const char *name, void (*fn)(void *), void *arg);
void thread_yield(void);
void thread_sleep(uint64_t ms);
__attribute__((noreturn)) void thread_exit(void);
struct thread *current(void);
void sched_list(void);
