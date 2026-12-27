/* treiber.c - R. K. Treiber's lock-free stack (1986), and its ABA problem.
 * Usage: ./treiber demo          a scripted interleaving that triggers ABA
 *        ./treiber stress [N]    threads pop a node and push it straight back */
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct node { int value; struct node *next; };
static struct node *_Atomic top;

static void push(struct node *n)
{
	struct node *old = atomic_load_explicit(&top, memory_order_relaxed);
	do
		n->next = old;			/* link to what we believe is the top ... */
	while (!atomic_compare_exchange_weak_explicit(&top, &old, n,	/* ... and swing top to us */
						      memory_order_release, memory_order_relaxed));
}

/* the hook lets the demo pause a thread between reading next and the CAS */
static void (*between)(void);

static struct node *pop(void)
{
	struct node *old = atomic_load_explicit(&top, memory_order_acquire);
	struct node *next;
	do {
		if (!old) return NULL;
		next = old->next;		/* read old's successor ... */
		if (between) between();
	} while (!atomic_compare_exchange_weak_explicit(&top, &old, next,	/* ... then swing top to it */
							memory_order_acquire, memory_order_acquire));
	return old;
}

static void print_stack(const char *label)
{
	printf("%s:", label);
	int n = 0;
	for (struct node *p = atomic_load(&top); p && n < 10; p = p->next, n++)
		printf(" %d", p->value);
	printf("%s\n", n == 10 ? " ..." : "");
}

/* ---- the scripted ABA ---- */
static sem_t go_b, go_a;
static int a_waits;
static void a_pause(void)
{
	if (a_waits) {			/* thread A stops here once, holding old=A, next=B */
		a_waits = 0;
		sem_post(&go_b);
		sem_wait(&go_a);
	}
}
static void *thread_a(void *arg)
{
	(void)arg;
	struct node *n = pop();
	printf("A: popped %d\n", n ? n->value : -1);
	return NULL;
}

static void demo(void)
{
	static struct node na = { .value = 1 }, nb = { .value = 2 }, nc = { .value = 3 };
	push(&nc); push(&nb); push(&na);
	print_stack("initial stack (top first)");
	sem_init(&go_b, 0, 0);
	sem_init(&go_a, 0, 0);
	a_waits = 1;
	between = a_pause;
	pthread_t a;
	pthread_create(&a, NULL, thread_a, NULL);
	sem_wait(&go_b);		/* A has read top = 1, next = 2, and is paused */
	printf("A: paused with old = node 1, next = node 2\n");
	between = NULL;
	struct node *x = pop(), *y = pop();
	printf("B: popped %d, popped %d\n", x->value, y->value);
	push(x);			/* node 1 comes back: the top is \"A\" again */
	printf("B: pushed %d back\n", x->value);
	print_stack("stack after B");
	sem_post(&go_a);		/* A resumes: its CAS(top, 1, 2) succeeds */
	pthread_join(a, NULL);
	print_stack("stack after A");
	printf("node 2 is owned by B (popped), yet it is the top of the stack again\n");
}

/* ---- the stress test ---- */
#define NODES 64
static atomic_long empty_pops;
static long iters = 1000000;
static void *stress_worker(void *arg)
{
	(void)arg;
	for (long i = 0; i < iters; i++) {
		struct node *n = pop();
		if (!n) { atomic_fetch_add(&empty_pops, 1); continue; }
		push(n);		/* straight back: the classic way to recycle a node */
	}
	return NULL;
}

static void stress(int nt)
{
	static struct node nodes[NODES];
	for (int i = 0; i < NODES; i++) { nodes[i].value = i; push(&nodes[i]); }
	pthread_t t[16];
	for (int i = 0; i < nt; i++) pthread_create(&t[i], NULL, stress_worker, NULL);
	for (int i = 0; i < nt; i++) pthread_join(t[i], NULL);
	/* walk the stack: every node exactly once, and no cycle */
	int seen[NODES] = { 0 }, count = 0, dup = 0;
	for (struct node *p = atomic_load(&top); p && count <= 2 * NODES; p = p->next, count++)
		if (seen[p->value]++) dup++;
	int missing = 0;
	for (int i = 0; i < NODES; i++) missing += !seen[i];
	printf("%d threads x %ld pop/push: %d nodes reachable (expected %d), %d missing, %d duplicates%s, %ld empty pops\n",
	       nt, iters, count, NODES, missing, dup, count > 2 * NODES ? " (cycle)" : "", (long)empty_pops);
}

int main(int argc, char **argv)
{
	if (argc > 1 && !strcmp(argv[1], "demo")) demo();
	else stress(argc > 2 ? atoi(argv[2]) : 4);
	return 0;
}
