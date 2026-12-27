/* wc1.c: count distinct words, the obvious way: a chained hash table, one malloc per node
 * and one strdup per word. usage: wc1 FILE */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct node { char *word; long count; struct node *next; };
static struct node **table;
static size_t nbuckets = 1024, nwords;

static size_t hash(const char *s) { size_t h = 14695981039346656037UL; while (*s) h = (h ^ (unsigned char)*s++) * 1099511628211UL; return h; }

static void grow(void)                       /* double the table, rehash every node */
{
	struct node **old = table; size_t n = nbuckets;
	nbuckets *= 2; table = calloc(nbuckets, sizeof *table);
	for (size_t i = 0; i < n; i++)
		for (struct node *p = old[i], *next; p; p = next) {
			next = p->next; size_t h = hash(p->word) % nbuckets;
			p->next = table[h]; table[h] = p;
		}
	free(old);
}

static void add(const char *w)
{
	size_t h = hash(w) % nbuckets;
	for (struct node *p = table[h]; p; p = p->next)
		if (!strcmp(p->word, w)) { p->count++; return; }
	struct node *p = malloc(sizeof *p);
	p->word = strdup(w); p->count = 1; p->next = table[h]; table[h] = p;
	if (++nwords > nbuckets) grow();
}

int main(int argc, char **argv)
{
	table = calloc(nbuckets, sizeof *table);
	FILE *f = fopen(argv[1], "r"); char w[256];
	while (fscanf(f, "%255s", w) == 1) add(w);
	printf("%zu distinct words\n", nwords);
	return 0;
}
