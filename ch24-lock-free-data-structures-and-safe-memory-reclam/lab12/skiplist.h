/* skiplist.h - insert-only lock-free skip list (after Fraser 2004 and Herlihy and Shavit's textbook,
 * without deletion, so nodes are never unlinked and need no reclamation).
 * A node is in the set once it is linked at level 0; upper levels are only shortcuts. */
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>

#define SL_MAXL 24

struct sl_node {
	uint64_t key;
	int level;
	_Atomic(struct sl_node *) next[];	/* level entries */
};

struct skiplist { struct sl_node *head; };

static struct sl_node *sl_alloc(uint64_t key, int level)
{
	struct sl_node *n = malloc(sizeof *n + level * sizeof n->next[0]);
	n->key = key;
	n->level = level;
	for (int i = 0; i < level; i++) atomic_init(&n->next[i], NULL);
	return n;
}

static void sl_init(struct skiplist *s) { s->head = sl_alloc(0, SL_MAXL); }	/* keys are > 0 */

static int sl_random_level(uint64_t *seed)	/* level k with probability 2^-k */
{
#ifdef SL_LEVEL
	(void)seed;
	return SL_LEVEL;			/* testing: every node gets the same height */
#endif
	*seed ^= *seed << 13; *seed ^= *seed >> 7; *seed ^= *seed << 17;
	int l = 1 + __builtin_ctzll(*seed | (1ULL << (SL_MAXL - 1)));
	return l;
}

/* Fill preds/succs at every level; return 1 if key is present at level 0. */
static int sl_find(struct skiplist *s, uint64_t key, struct sl_node **preds, struct sl_node **succs)
{
	struct sl_node *x = s->head;
	for (int i = SL_MAXL - 1; i >= 0; i--) {
		struct sl_node *n = atomic_load_explicit(&x->next[i], memory_order_acquire);
		while (n && n->key < key) {
			x = n;
			n = atomic_load_explicit(&x->next[i], memory_order_acquire);
		}
		preds[i] = x;
		succs[i] = n;
	}
	return succs[0] && succs[0]->key == key;
}

static int sl_contains(struct skiplist *s, uint64_t key)
{
	struct sl_node *preds[SL_MAXL], *succs[SL_MAXL];
	return sl_find(s, key, preds, succs);
}

/* Returns 1 if inserted, 0 if already present. */
static int sl_insert(struct skiplist *s, uint64_t key, uint64_t *seed)
{
	struct sl_node *preds[SL_MAXL], *succs[SL_MAXL];
	int lvl = sl_random_level(seed);
	struct sl_node *n = sl_alloc(key, lvl);
	for (;;) {				/* level 0: the linearization point */
		if (sl_find(s, key, preds, succs)) { free(n); return 0; }
		for (int i = 0; i < lvl; i++)
			atomic_store_explicit(&n->next[i], succs[i], memory_order_relaxed);
		struct sl_node *expect = succs[0];
		if (atomic_compare_exchange_strong_explicit(&preds[0]->next[0], &expect, n,
				memory_order_release, memory_order_relaxed))
			break;
	}
	for (int i = 1; i < lvl; i++) {		/* upper levels: shortcuts, linked one by one */
		for (;;) {
			struct sl_node *expect = succs[i];
			if (atomic_compare_exchange_strong_explicit(&preds[i]->next[i], &expect, n,
					memory_order_release, memory_order_relaxed))
				break;
#ifndef BUG_STALE_PRED
			sl_find(s, key, preds, succs);	/* the level changed under us: look again */
#else
			succs[i] = expect;		/* bug: keep the old pred, take its new successor */
#endif
			atomic_store_explicit(&n->next[i], succs[i], memory_order_relaxed);
		}
	}
	return 1;
}
