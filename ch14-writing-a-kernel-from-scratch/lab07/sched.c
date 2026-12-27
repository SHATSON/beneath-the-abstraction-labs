/* sched.c - kernel threads with a preemptive round-robin scheduler */
#include "io.h"
#include "kernel.h"
#include "sched.h"
#include "spinlock.h"
#include "vmm.h"

#define QUANTUM 5                         /* ticks (50 ms) before a running thread is preempted */
#define YIELD_VECTOR 0x81

static struct thread *threads;            /* every thread, in creation order */
static struct thread *cur;
static struct thread *idle_thread;
static int next_tid;
static uint64_t slice_left = QUANTUM;
static spinlock_t sched_lock;
uint64_t context_switches;

struct thread *current(void) { return cur; }

static void thread_trampoline(void (*fn)(void *), void *arg)
{
    sti();                                /* new threads start with interrupts on */
    fn(arg);
    thread_exit();
}

struct thread *thread_create(const char *name, void (*fn)(void *), void *arg)
{
    struct thread *t = kmalloc(sizeof *t);
    memset(t, 0, sizeof *t);
    t->tid = next_tid++;
    strncpy0(t->name, name, sizeof t->name);
    t->kstack = kmalloc(KSTACK_SIZE);
    t->kstack_top = (uint64_t)t->kstack + KSTACK_SIZE;
    /* Build the frame the interrupt return path expects, as if the thread had been
     * interrupted at the first instruction of thread_trampoline(fn, arg). */
    struct regs *r = (struct regs *)(t->kstack_top - sizeof(struct regs));
    memset(r, 0, sizeof *r);
    r->rip = (uint64_t)thread_trampoline;
    r->rdi = (uint64_t)fn;
    r->rsi = (uint64_t)arg;
    r->cs = KCODE; r->ss = KDATA;
    r->rflags = 0x002;                    /* interrupts off until the trampoline enables them */
    r->rsp = t->kstack_top - 8;           /* as if a return address had been pushed */
    t->frame = r;
    t->state = T_READY;
    spin_lock(&sched_lock);
    struct thread **p = &threads;
    while (*p) p = &(*p)->next;
    *p = t;
    spin_unlock(&sched_lock);
    return t;
}

/* Pick the next READY thread after cur, round robin; the idle thread only if none. */
static struct thread *pick_next(void)
{
    struct thread *t = cur;
    for (;;) {
        t = t->next ? t->next : threads;
        if (t->state == T_SLEEPING && ticks >= t->wake_tick) t->state = T_READY;
        if (t->state == T_READY && t != idle_thread) return t;
        if (t == cur) break;
    }
    if (cur->state == T_RUNNING) return cur;
    return idle_thread;
}

/* Called with the interrupted thread's frame; returns the frame to resume. */
static struct regs *schedule(struct regs *r)
{
    cur->frame = r;
    if (cur->state == T_RUNNING) cur->state = T_READY;
    struct thread *next = pick_next();
    if (next != cur) context_switches++;
    cur = next;
    cur->state = T_RUNNING;
    slice_left = QUANTUM;
    tss_set_kernel_stack(cur->kstack_top);               /* Lab 8: where user-mode interrupts land */
    uint64_t want = cur->proc ? process_pml4(cur->proc) : kernel_pml4;
    if (read_cr3() != want) write_cr3(want);             /* Lab 8: switch address space */
    return cur->frame;
}

struct regs *sched_tick(struct regs *r)
{
    if (!cur) return r;
    cur->ticks_run++;
    if (--slice_left > 0) {
        /* still wake sleepers on time when the running thread is the idle thread */
        if (cur != idle_thread) return r;
    }
    return schedule(r);
}

static struct regs *yield_irq(struct regs *r) { return schedule(r); }
struct regs *schedule_from(struct regs *r) { return schedule(r); }

void thread_yield(void) { __asm__ volatile("int $0x81" : : : "memory"); }

void thread_sleep(uint64_t ms)
{
    cli();
    cur->wake_tick = ticks + (ms * 100 + 999) / 1000;
    cur->state = T_SLEEPING;
    thread_yield();                                      /* int works with IF=0; we resume with IF restored */
    sti();
}

void thread_exit(void)
{
    cli();
    cur->state = T_DEAD;                                 /* reaped by the idle thread */
    thread_yield();
    panic("dead thread %d was scheduled", cur->tid);
}

static void idle(void *arg)
{
    (void)arg;
    for (;;) {
        /* Reap dead threads: their stacks can be freed now that they don't run on them. */
        spin_lock(&sched_lock);
        for (struct thread **p = &threads; *p; ) {
            struct thread *t = *p;
            if (t->state == T_DEAD && t != cur) { *p = t->next; kfree(t->kstack); kfree(t); }
            else p = &t->next;
        }
        spin_unlock(&sched_lock);
        hlt();
    }
}

void sched_init(void)
{
    /* The boot code becomes thread 0, "kmain"; it already has a stack. */
    struct thread *t = kmalloc(sizeof *t);
    memset(t, 0, sizeof *t);
    t->tid = next_tid++;
    strncpy0(t->name, "kmain", sizeof t->name);
    t->state = T_RUNNING;
    threads = cur = t;
    idle_thread = thread_create("idle", idle, NULL);
    irq_register(YIELD_VECTOR, yield_irq);
}

void sched_list(void)
{
    static const char *names[] = { "ready", "running", "sleeping", "blocked", "dead" };
    kprintf("  TID NAME             STATE     TICKS\n");
    for (struct thread *t = threads; t; t = t->next)
        kprintf("  %3d %-16s %-9s %5lu\n", t->tid, t->name, names[t->state], t->ticks_run);
}
