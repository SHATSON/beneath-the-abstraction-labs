/* fl.h: a free-list allocator with boundary tags and immediate coalescing.
 *
 * Every block has an 8-byte header and an 8-byte footer holding its size with
 * the low bit set if allocated. The footer lets free() find the block before
 * it in O(1), so neighbours merge immediately. Free blocks hold a doubly
 * linked list (next, prev) in their payload. Placement is first fit or best fit.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

#define FL_ALIGN 16
#define FL_MIN   32                     /* header + next + prev + footer */
typedef uint64_t tag;

struct fl {
	char *start, *end;                  /* the heap: [start, end) */
	char *brk;                          /* everything below brk has been formatted as blocks */
	char *limit;                        /* reserved address space */
	char *free;                         /* first free block */
	int best;                           /* 1: best fit, 0: first fit */
	size_t peak;                        /* highest brk - start */
};

#define HDR(b)        ((tag *)(b))
#define SIZE(b)       (*HDR(b) & ~(tag)15)
#define USED(b)       (*HDR(b) & 1)
#define FTR(b)        ((tag *)((char *)(b) + SIZE(b) - 8))
#define NEXT_FREE(b)  (((char **)((char *)(b) + 8))[0])
#define PREV_FREE(b)  (((char **)((char *)(b) + 8))[1])

static inline void fl_set(char *b, size_t size, int used) { *HDR(b) = size | used; *FTR(b) = size | used; }

static inline void fl_unlink(struct fl *h, char *b)
{
	if (PREV_FREE(b)) NEXT_FREE(PREV_FREE(b)) = NEXT_FREE(b); else h->free = NEXT_FREE(b);
	if (NEXT_FREE(b)) PREV_FREE(NEXT_FREE(b)) = PREV_FREE(b);
}
static inline void fl_push(struct fl *h, char *b)
{
	NEXT_FREE(b) = h->free; PREV_FREE(b) = NULL;
	if (h->free) PREV_FREE(h->free) = b;
	h->free = b;
}

static inline int fl_init(struct fl *h, size_t reserve, int best)
{
	/* Reserve address space; pages cost nothing until used. A fake allocated
	 * 8-byte footer at the start and header at brk act as fences for coalescing. */
	char *m = mmap(NULL, reserve, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	if (m == MAP_FAILED) return -1;
	*(tag *)(m + 16) = 1;               /* prologue footer: "allocated" */
	h->start = h->brk = m + 24;         /* blocks start at 8 mod 16, so payloads (+8) are 16-aligned */
	*HDR(h->brk) = 1;                   /* epilogue header: size 0, allocated */
	h->limit = m + reserve; h->free = NULL; h->best = best; h->peak = 0;
	return 0;
}

static inline char *fl_coalesce(struct fl *h, char *b)
{
	size_t size = SIZE(b);
	char *next = b + size;
	if (!USED(next)) { fl_unlink(h, next); size += SIZE(next); }
	tag prevftr = *(tag *)(b - 8);
	if (!(prevftr & 1)) { char *prev = b - (prevftr & ~(tag)15); fl_unlink(h, prev); size += SIZE(prev); b = prev; }
	fl_set(b, size, 0);
	return b;
}

static inline void *fl_malloc(struct fl *h, size_t n)
{
	size_t need = (n + 16 + FL_ALIGN - 1) & ~(size_t)(FL_ALIGN - 1);    /* + header + footer */
	if (need < FL_MIN) need = FL_MIN;
	char *fit = NULL;
	for (char *b = h->free; b; b = NEXT_FREE(b))
		if (SIZE(b) >= need && (!fit || SIZE(b) < SIZE(fit))) { fit = b; if (!h->best || SIZE(b) == need) break; }
	if (!fit) {                                       /* grow the heap */
		if (h->brk + need + 8 > h->limit) return NULL;
		fit = h->brk; fl_set(fit, need, 0);
		h->brk += need; *HDR(h->brk) = 1;             /* new epilogue */
		if ((size_t)(h->brk - h->start) > h->peak) h->peak = h->brk - h->start;
		fit = fl_coalesce(h, fit);                    /* merge with a free block just before it */
		fl_push(h, fit);
	}
	fl_unlink(h, fit);
	size_t size = SIZE(fit);
	if (size - need >= FL_MIN) {                      /* split, return the rest to the list */
		fl_set(fit, need, 1);
		char *rest = fit + need; fl_set(rest, size - need, 0); fl_push(h, rest);
	} else fl_set(fit, size, 1);
	return fit + 8;
}

static inline void fl_free(struct fl *h, void *p)
{
	if (!p) return;
	char *b = (char *)p - 8;
	fl_set(b, SIZE(b), 0);
	fl_push(h, fl_coalesce(h, b));
}

static inline size_t fl_usable(void *p) { return SIZE((char *)p - 8) - 16; }
