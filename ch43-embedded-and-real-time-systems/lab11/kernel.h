/* kernel.h - a minimal preemptive RTOS kernel for Cortex-M3: priorities, sleep, mutexes. */
#include <stdint.h>
#define MAX_TASKS 8
enum state { READY, SLEEPING, BLOCKED, DONE };
typedef struct task {
    uint32_t *sp;                  /* saved stack pointer: MUST be first (used by PendSV) */
    uint8_t prio, base_prio;       /* effective and assigned priority (higher = more urgent) */
    volatile enum state state;     /* changed by interrupt handlers */
    uint32_t wake;                 /* wake-up tick */
    volatile uint32_t cpu;         /* ticks of CPU consumed: changed by SysTick */
    const char *name;
} task_t;
typedef struct { task_t *owner; } mutex_t;

void k_create(void (*fn)(void), uint8_t prio, const char *name);
void k_start(void);                /* never returns */
void k_sleep(uint32_t ticks);
void k_burn(uint32_t ticks);       /* consume this many ticks of *CPU* time */
void k_lock(mutex_t *m);
void k_unlock(mutex_t *m);
uint32_t k_now(void);
extern int k_inherit;              /* 1: priority inheritance on mutexes */
