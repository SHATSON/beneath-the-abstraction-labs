/* hp.h - hazard pointers (Maged Michael, IEEE TPDS 2004), minimal version.
 * Each thread owns HP_SLOTS published pointers. Before dereferencing a shared pointer,
 * a thread publishes it in a slot and re-checks that it is still reachable; a retired
 * node is freed only when no slot of any thread holds it. */
#include <stdatomic.h>
#include <stdlib.h>

#define HP_MAXT 64
#define HP_SLOTS 2
#define HP_R (2 * HP_MAXT * HP_SLOTS)		/* scan when this many nodes are retired */

static void *_Atomic hp[HP_MAXT][HP_SLOTS];
static atomic_int hp_nthreads;
static atomic_long hp_freed, hp_scans;
static _Thread_local int hp_tid = -1;
static _Thread_local void *hp_retired[HP_R];
static _Thread_local int hp_nretired;

static inline int hp_me(void)
{
	if (hp_tid < 0) hp_tid = atomic_fetch_add(&hp_nthreads, 1);	/* first use: take a row */
	return hp_tid;
}

/* publish p; seq_cst so the store is visible before our re-check of the source (SB!) */
static inline void *hp_protect(int slot, void *p)
{
	atomic_store_explicit(&hp[hp_me()][slot], p, memory_order_seq_cst);
	return p;
}
static inline void hp_clear(int slot)
{
	atomic_store_explicit(&hp[hp_me()][slot], NULL, memory_order_release);
}

static int ptr_cmp(const void *a, const void *b)
{
	void *x = *(void *const *)a, *y = *(void *const *)b;
	return (x > y) - (x < y);
}

static void hp_scan(void)
{
	void *haz[HP_MAXT * HP_SLOTS];
	int nh = 0, n = atomic_load(&hp_nthreads);
	atomic_fetch_add_explicit(&hp_scans, 1, memory_order_relaxed);
	for (int t = 0; t < n; t++)		/* 1. snapshot every published hazard */
		for (int s = 0; s < HP_SLOTS; s++) {
			void *p = atomic_load_explicit(&hp[t][s], memory_order_seq_cst);
			if (p) haz[nh++] = p;
		}
	qsort(haz, nh, sizeof *haz, ptr_cmp);
	int keep = 0;				/* 2. free what nobody protects, keep the rest */
	for (int i = 0; i < hp_nretired; i++) {
		void *p = hp_retired[i];
		if (bsearch(&p, haz, nh, sizeof *haz, ptr_cmp))
			hp_retired[keep++] = p;
		else {
			free(p);
			atomic_fetch_add_explicit(&hp_freed, 1, memory_order_relaxed);
		}
	}
	hp_nretired = keep;
}

static void hp_retire(void *p)
{
	hp_retired[hp_nretired++] = p;
	if (hp_nretired == HP_R)
		hp_scan();
}
