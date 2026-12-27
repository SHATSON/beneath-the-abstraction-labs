/* wc2.c: the same count with two allocations instead of 400,000: all words in one
 * growing string arena, and an open-addressing table of 8-byte entries that refer
 * to the arena by offset. usage: wc2 FILE */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct entry { uint32_t off, count; };       /* off 0 means empty: arena[0] is never used */
static struct entry *table;
static size_t cap = 1024, nwords;
static char *arena; static size_t used = 1, arena_cap = 1 << 16;

static size_t hash(const char *s) { size_t h = 14695981039346656037UL; while (*s) h = (h ^ (unsigned char)*s++) * 1099511628211UL; return h; }

static struct entry *slot(struct entry *t, size_t n, const char *w)   /* linear probing */
{
	for (size_t i = hash(w) & (n - 1);; i = (i + 1) & (n - 1))
		if (!t[i].off || !strcmp(arena + t[i].off, w)) return &t[i];
}

static void grow(void)
{
	struct entry *old = table; size_t n = cap;
	cap *= 2; table = calloc(cap, sizeof *table);
	for (size_t i = 0; i < n; i++)
		if (old[i].off) *slot(table, cap, arena + old[i].off) = old[i];
	free(old);
}

static void add(const char *w)
{
	struct entry *e = slot(table, cap, w);
	if (e->off) { e->count++; return; }
	size_t len = strlen(w) + 1;
	if (used + len > arena_cap) arena = realloc(arena, arena_cap *= 2);   /* big blocks: mremap, no copy */
	memcpy(arena + used, w, len);
	e->off = used; e->count = 1; used += len;
	if (++nwords * 4 > cap * 3) grow();          /* keep the load factor under 3/4 */
}

int main(int argc, char **argv)
{
	table = calloc(cap, sizeof *table); arena = malloc(arena_cap);
	FILE *f = fopen(argv[1], "r"); char w[256];
	while (fscanf(f, "%255s", w) == 1) add(w);
	printf("%zu distinct words, %zu bytes of text\n", nwords, used - 1);
	return 0;
}
