/* uthread.c: M user threads multiplexed onto N kernel threads.
 *
 * One global run queue, protected by a mutex. Each worker (a pthread) loops:
 * take a user thread off the queue, switch to it, and when it switches back,
 * put it back on the queue (or free it if it finished). Putting it back only
 * after the switch has completed matters: until then the thread is still
 * running on its own stack, and another worker must not pick it up.
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include "uthread.h"

#define STACK_SIZE (64 * 1024)

void uswitch(void **save, void *to);

struct uthread {
	void *sp;               /* saved stack pointer while not running */
	void (*fn)(void *);
	void *arg;
	int done;
	struct uthread *next;
	char *stack;
};

static struct uthread *head, *tail;     /* the run queue */
static long live;                       /* user threads not yet finished */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static __thread struct uthread *current;  /* user thread on this worker */
static __thread void *worker_sp;          /* the worker's own saved context */
static __thread int worker_id;

static void push(struct uthread *t)
{
	t->next = NULL;
	if (tail) tail->next = t; else head = t;
	tail = t;
}

static struct uthread *pop(void)
{
	struct uthread *t = head;
	if (t && !(head = t->next)) tail = NULL;
	return t;
}

/* Every user thread starts here, on its own fresh stack. */
static void trampoline(void)
{
	current->fn(current->arg);
	current->done = 1;
	uswitch(&current->sp, worker_sp);   /* never comes back */
}

void uth_create(void (*fn)(void *), void *arg)
{
	struct uthread *t = calloc(1, sizeof *t);
	t->fn = fn; t->arg = arg;
	t->stack = malloc(STACK_SIZE);
	/* Build the frame uswitch expects to pop: six zeroed registers, then a
	 * return address. Keep the stack 16-byte aligned as the ABI requires at
	 * a call: after 'ret' pops trampoline, rsp+8 must be a multiple of 16. */
	uintptr_t top = ((uintptr_t)t->stack + STACK_SIZE) & ~(uintptr_t)15;
	void **sp = (void **)top;
	*--sp = 0;                       /* fake return address for trampoline */
	*--sp = (void *)trampoline;      /* uswitch's 'ret' goes here */
	for (int i = 0; i < 6; i++) *--sp = 0;  /* rbp rbx r12 r13 r14 r15 */
	t->sp = sp;
	pthread_mutex_lock(&lock); push(t); live++; pthread_mutex_unlock(&lock);
}

void uth_yield(void)
{
	uswitch(&current->sp, worker_sp);   /* back to this worker's loop */
}

int uth_self_worker(void) { return worker_id; }

static void *worker(void *arg)
{
	worker_id = (int)(intptr_t)arg;
	for (;;) {
		pthread_mutex_lock(&lock);
		struct uthread *t = pop();
		long left = live;
		pthread_mutex_unlock(&lock);
		if (!t) {
			if (left == 0) return NULL;
			sched_yield();          /* others are running elsewhere */
			continue;
		}
		current = t;
		uswitch(&worker_sp, t->sp);     /* run it until it yields or ends */
		current = NULL;
		pthread_mutex_lock(&lock);
		if (t->done) { live--; free(t->stack); free(t); }
		else push(t);
		pthread_mutex_unlock(&lock);
	}
}

void uth_run(int nworkers)
{
	pthread_t tid[64];
	for (int i = 1; i < nworkers; i++)
		pthread_create(&tid[i], NULL, worker, (void *)(intptr_t)i);
	worker((void *)0);                  /* the calling thread is worker 0 */
	for (int i = 1; i < nworkers; i++)
		pthread_join(tid[i], NULL);
}
