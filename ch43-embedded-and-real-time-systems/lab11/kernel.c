/* kernel.c - context switching in PendSV, scheduling on SysTick, priority-inheriting mutexes. */
#include "kernel.h"
#define REG(a) (*(volatile uint32_t *)(a))
#define ICSR   REG(0xE000ED04)
#define SHPR3  REG(0xE000ED20)
#define SYST_CSR REG(0xE000E010)
#define SYST_RVR REG(0xE000E014)
#define SYST_CVR REG(0xE000E018)
#define PENDSV() (ICSR = 1u << 28)

static task_t tasks[MAX_TASKS];
static uint32_t stacks[MAX_TASKS][256];
static int ntasks;
static task_t idle_task;
static uint32_t idle_stack[64];
task_t *volatile k_current;        /* read by the PendSV assembly; changes under our feet */
static volatile uint32_t ticks;
int k_inherit;

static void irq_off(void) { __asm volatile ("cpsid i" ::: "memory"); }
static void irq_on(void)  { __asm volatile ("cpsie i" ::: "memory"); }
uint32_t k_now(void) { return ticks; }

static void task_exit(void) { irq_off(); k_current->state = DONE; PENDSV(); irq_on(); for (;;) { } }

/* Build the stack a task will "return" into: the hardware exception frame, then r4-r11. */
static uint32_t *init_stack(uint32_t *top, void (*fn)(void)) {
    uint32_t *sp = top;
    *--sp = 1u << 24;              /* xPSR: Thumb bit */
    *--sp = (uint32_t)fn;          /* PC */
    *--sp = (uint32_t)task_exit;   /* LR: where fn returns to */
    for (int i = 0; i < 5; i++) *--sp = 0;   /* r12, r3, r2, r1, r0 */
    for (int i = 0; i < 8; i++) *--sp = 0;   /* r11..r4, saved by software */
    return sp;
}

static void idle(void) { for (;;) __asm volatile ("wfi"); }

void k_create(void (*fn)(void), uint8_t prio, const char *name) {
    task_t *t = &tasks[ntasks];
    t->sp = init_stack(&stacks[ntasks][256], fn);
    t->prio = t->base_prio = prio; t->state = READY; t->name = name;
    ntasks++;
}

/* Pick the highest-priority READY task; among equals, the one after the current (round robin). */
task_t *k_schedule(void) {
    task_t *best = &idle_task;
    int start = (k_current >= tasks && k_current < tasks + ntasks) ? (int)(k_current - tasks) + 1 : 0;
    for (int n = 0; n < ntasks; n++) {
        task_t *t = &tasks[(start + n) % ntasks];
        if (t->state == READY && (best == &idle_task || t->prio > best->prio)) best = t;
    }
    k_current = best;
    return best;
}

/* PendSV: save r4-r11 of the outgoing task on its process stack, switch, restore the incoming. */
__attribute__((naked)) void PendSV_Handler(void) {
    __asm volatile (
        "cpsid i              \n"
        "mrs   r0, psp        \n"
        "stmdb r0!, {r4-r11}  \n"   /* push the callee-saved registers */
        "ldr   r1, =k_current \n"
        "ldr   r2, [r1]       \n"
        "str   r0, [r2]       \n"   /* k_current->sp = r0 */
        "push  {lr}           \n"
        "bl    k_schedule     \n"   /* returns the next task in r0 */
        "pop   {lr}           \n"
        "ldr   r0, [r0]       \n"   /* r0 = next->sp */
        "ldmia r0!, {r4-r11}  \n"
        "msr   psp, r0        \n"
        "cpsie i              \n"
        "bx    lr             \n"); /* EXC_RETURN: unstack the rest from PSP, thread mode */
}

/* SVC: start the first task. */
__attribute__((naked)) void SVC_Handler(void) {
    __asm volatile (
        "ldr   r1, =k_current \n"
        "ldr   r1, [r1]       \n"
        "ldr   r0, [r1]       \n"
        "ldmia r0!, {r4-r11}  \n"
        "msr   psp, r0        \n"
        "ldr   lr, =0xFFFFFFFD\n"   /* return to thread mode, using PSP */
        "bx    lr             \n");
}

void SysTick_Handler(void) {
    ticks++;
    k_current->cpu++;              /* charge the tick to whoever was running */
    for (int i = 0; i < ntasks; i++)
        if (tasks[i].state == SLEEPING && tasks[i].wake <= ticks) tasks[i].state = READY;
    PENDSV();                      /* reschedule on every tick */
}

void k_start(void) {
    idle_task.sp = init_stack(&idle_stack[64], idle);
    idle_task.state = READY; idle_task.name = "idle";
    SHPR3 = (0xFFu << 16) | (0xC0u << 24);   /* PendSV lowest, SysTick just above it */
    SYST_RVR = 12500 - 1; SYST_CVR = 0; SYST_CSR = 7;   /* 1 kHz from the 12.5 MHz clock */
    k_schedule();
    __asm volatile ("svc 0");
    for (;;) { }
}

void k_sleep(uint32_t n) {
    irq_off();
    k_current->wake = ticks + n; k_current->state = SLEEPING;
    PENDSV();
    irq_on();                      /* PendSV runs here and switches away */
}

void k_burn(uint32_t n) {
    uint32_t until = k_current->cpu + n;
    while (k_current->cpu < until) { }
}

void k_lock(mutex_t *m) {
    irq_off();
    while (m->owner) {
        if (k_inherit && m->owner->prio < k_current->prio)
            m->owner->prio = k_current->prio;          /* lend our priority to the owner */
        k_current->state = BLOCKED;
        PENDSV(); irq_on();                            /* switch away until unlocked */
        irq_off();
    }
    m->owner = k_current;
    irq_on();
}

void k_unlock(mutex_t *m) {
    irq_off();
    m->owner = 0;
    k_current->prio = k_current->base_prio;            /* give back any inherited priority */
    for (int i = 0; i < ntasks; i++)                   /* waiters retry; the scheduler picks the best */
        if (tasks[i].state == BLOCKED) tasks[i].state = READY;
    PENDSV();
    irq_on();
}
