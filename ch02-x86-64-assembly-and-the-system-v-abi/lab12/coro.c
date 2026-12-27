/* coro.c - stackful coroutines on top of ctx_switch, plus a speed test
 * against glibc's swapcontext.
 * Build: cc -std=gnu17 -O2 -o coro coro.c switch.o
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <ucontext.h>

void ctx_switch(void **save_sp, void *load_sp);

typedef struct coro {
    void *sp;                 /* the coroutine's saved stack pointer */
    void *caller_sp;          /* where to go back to on yield */
    void (*fn)(struct coro *);
    long value;               /* the last value yielded */
    int done;
    char *stack;
} coro;

static coro *current;         /* the coroutine that is running */

static void yield(coro *c, long v)
{
    c->value = v;
    ctx_switch(&c->sp, c->caller_sp);
}

/* Returns 1 with c->value set, or 0 once the coroutine has finished. */
static int resume(coro *c)
{
    if (c->done) return 0;
    current = c;
    ctx_switch(&c->caller_sp, c->sp);
    return !c->done;
}

/* First code a new coroutine runs. It must never return: there is no
 * caller frame beneath it on the new stack. */
static void coro_entry(void)
{
    coro *c = current;
    c->fn(c);
    c->done = 1;
    ctx_switch(&c->sp, c->caller_sp);
    abort();                  /* unreachable: a finished coroutine is never resumed */
}

static coro *coro_new(void (*fn)(coro *), size_t stack_size)
{
    coro *c = calloc(1, sizeof *c);
    c->fn = fn;
    c->stack = malloc(stack_size);
    /* Build the frame ctx_switch expects to pop: six saved registers
     * (all zero) followed by a return address. The top must be 16-byte
     * aligned so coro_entry starts with rsp % 16 == 8, as if called. */
    uintptr_t top = ((uintptr_t)c->stack + stack_size) & ~(uintptr_t)15;
    uint64_t *sp = (uint64_t *)(top - 64);
    for (int i = 0; i < 6; i++) sp[i] = 0;    /* r15, r14, r13, r12, rbx, rbp */
    sp[6] = (uint64_t)coro_entry;             /* ret pops this */
    sp[7] = 0;                                /* padding */
    c->sp = sp;
    return c;
}

static void coro_free(coro *c) { free(c->stack); free(c); }

/* --- Example 1: a generator ------------------------------------------- */
static void fib_gen(coro *c)
{
    long a = 0, b = 1;
    for (int i = 0; i < 15; i++) {
        yield(c, a);          /* local variables survive across yields */
        long t = a + b; a = b; b = t;
    }
}

/* --- Example 2: speed of a switch ------------------------------------- */
static void pinger(coro *c)
{
    for (long i = 0;; i++) yield(c, i);
}

static ucontext_t uc_main, uc_co;
static void uc_pinger(void)
{
    for (;;) swapcontext(&uc_co, &uc_main);
}

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(void)
{
    coro *g = coro_new(fib_gen, 64 * 1024);
    printf("fibonacci generator:");
    while (resume(g)) printf(" %ld", g->value);
    printf("\n");
    coro_free(g);

    enum { N = 10000000 };
    coro *p = coro_new(pinger, 64 * 1024);
    double t0 = now();
    for (long i = 0; i < N; i++) resume(p);
    double t_ours = now() - t0;
    printf("ctx_switch : %6.1f ns per resume+yield (last value %ld)\n",
           t_ours * 1e9 / N, p->value);
    coro_free(p);

    static char ustack[64 * 1024];
    getcontext(&uc_co);
    uc_co.uc_stack.ss_sp = ustack;
    uc_co.uc_stack.ss_size = sizeof ustack;
    uc_co.uc_link = &uc_main;
    makecontext(&uc_co, uc_pinger, 0);
    t0 = now();
    for (long i = 0; i < N; i++) swapcontext(&uc_main, &uc_co);
    double t_uc = now() - t0;
    printf("swapcontext: %6.1f ns per resume+yield\n", t_uc * 1e9 / N);
    return 0;
}
