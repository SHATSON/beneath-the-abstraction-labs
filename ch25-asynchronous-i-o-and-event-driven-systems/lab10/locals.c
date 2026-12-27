/* locals.c - a counter generator written with the CO_ macros: correct with the counter in the
 * struct, wrong with it as a local variable. */
#include <stdio.h>

#define CO_BEGIN(co)	switch ((co)->state) { case 0:
#define CO_YIELD(co, v)	do { (co)->state = __LINE__; return (v); __attribute__((fallthrough)); case __LINE__:; } while (0)
#define CO_END(co)	} (co)->state = -1; return -1

struct gen { int state, i; };

static int good(struct gen *g)		/* the counter lives in the struct: survives each yield */
{
	CO_BEGIN(g);
	for (g->i = 1; g->i <= 5; g->i++) CO_YIELD(g, g->i);
	CO_END(g);
}

static int bad(struct gen *g)		/* the counter is a local: it does not survive */
{
	int i;
	CO_BEGIN(g);
	for (i = 1; i <= 5; i++) CO_YIELD(g, i);
	CO_END(g);
}

int main(void)
{
	struct gen a = { 0 }, b = { 0 };
	int v;
	printf("good:");
	while ((v = good(&a)) >= 0) printf(" %d", v);
	printf("\nbad: ");
	for (int k = 0; k < 8 && (v = bad(&b)) >= 0; k++) printf(" %d", v);
	printf("\n");
}
