/* hardened.c: Lab 10's mymalloc with optional hardening, chosen at compile time:
 *
 *   -DCANARY      8 secret bytes after every block, checked on free (catches overflows)
 *   -DQUARANTINE  freed blocks are poisoned and held back before reuse (catches
 *                 writes after free, delays reuse so dangling pointers see poison)
 *   -DGUARD       every block gets its own pages, ending at an inaccessible page
 *                 (an overflow faults at the faulting instruction)
 */
#define HDR     32                                      /* 16-aligned and room for n and a spare */
struct header { uint32_t magic, kind; uint64_t val, n, spare; };  /* n: the size asked for */

#ifdef CANARY
#define TAIL 8
static uint64_t secret = 0x5DEECE66DULL;                /* replaced from /dev/urandom at start */
static uint64_t canary(void *p) { return secret ^ (uintptr_t)p; }
#else
#define TAIL 0
#endif

static void *finish(char *p, size_t n)                  /* record n, place the canary */
{
	((struct header *)(p - HDR))->n = n;
#ifdef CANARY
	uint64_t c = canary(p); memcpy(p + n, &c, 8);
#endif
	return p;
}

static void *do_malloc(size_t n)
{
	if (n > SIZE_MAX - 4 * 4096) { errno = ENOMEM; return NULL; }
	size_t total = n + HDR + TAIL;
#ifdef GUARD
	/* own pages; the block ends exactly where an inaccessible page begins */
	size_t len = ((total + 4095) & ~(size_t)4095) + 4096;
	char *m = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (m == MAP_FAILED) { errno = ENOMEM; return NULL; }
	if (mprotect(m + len - 4096, 4096, PROT_NONE)) {  /* fails at vm.max_map_count: no guard, so fail */
		munmap(m, len); errno = ENOMEM; return NULL;
	}
	char *p = m + len - 4096 - ((n + TAIL + 15) & ~(size_t)15);      /* keep 16-byte alignment */
	struct header *h = (struct header *)(p - HDR);
	h->magic = MAGIC; h->kind = LARGE; h->val = len; h->spare = (uintptr_t)m;
	return finish(p, n);
#else
	if (total <= class_size[NCLASS - 1]) {
		char *p = small_alloc(class_of(total));
		if (!p) { errno = ENOMEM; return NULL; }
		return finish(p, n);
	}
	size_t len = (total + 4095) & ~(size_t)4095;
	char *m = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (m == MAP_FAILED) { errno = ENOMEM; return NULL; }
	struct header *h = (struct header *)m; h->magic = MAGIC; h->kind = LARGE; h->val = len; h->spare = (uintptr_t)m;
	return finish(m + HDR, n);
#endif
}

void *malloc(size_t n) { return do_malloc(n); }

static void release(struct header *h)                   /* really give a block back */
{
	if (h->kind == LARGE) { munmap((void *)(uintptr_t)h->spare, h->val); return; }
	int c = h->val;
	pthread_mutex_lock(&lock);
	*(void **)((char *)h + HDR) = freelist[c]; freelist[c] = h;
	pthread_mutex_unlock(&lock);
}

#ifdef QUARANTINE
#define QSIZE 4096                                      /* blocks held back before reuse */
#define POISON 0xDF
static struct header *quarantine[QSIZE];
static unsigned qhead;
static pthread_mutex_t qlock = PTHREAD_MUTEX_INITIALIZER;
#endif

void free(void *p)
{
	if (!p) return;
	struct header *h = header_of(p);
	if (h->kind == ALIGNED) { h->magic = 0; free((char *)p - h->val); return; }
	if (h->kind != SMALL && h->kind != LARGE) die("mymalloc: corrupted header\n");
#ifdef CANARY
	uint64_t c; memcpy(&c, (char *)p + h->n, 8);
	if (c != canary(p)) die("mymalloc: heap overflow detected (canary overwritten)\n");
#endif
	h->magic = 0;                                       /* a second free() of this block will now die */
#ifdef QUARANTINE
	if (h->kind == SMALL) {
		memset(p, POISON, h->n);                        /* a dangling read now sees 0xdf... */
		pthread_mutex_lock(&qlock);
		struct header *old = quarantine[qhead]; quarantine[qhead] = h; qhead = (qhead + 1) % QSIZE;
		pthread_mutex_unlock(&qlock);
		if (!old) return;
		unsigned char *q = (unsigned char *)old + HDR;  /* was it written while in quarantine? */
		for (size_t i = 0; i < old->n; i++)
			if (q[i] != POISON) die("mymalloc: write after free detected\n");
		release(old);
		return;
	}
#endif
	release(h);
}

static size_t usable(void *p)                            /* exactly what was asked for: */
{                                                        /* writing past it is an overflow */
	struct header *h = header_of(p);
	if (h->kind == ALIGNED) return header_of((char *)p - h->val)->n - h->val;
	return h->n;
}

void *calloc(size_t a, size_t b)
{
	size_t n;
	if (__builtin_mul_overflow(a, b, &n)) { errno = ENOMEM; return NULL; }
	void *p = do_malloc(n);
	if (p) memset(p, 0, n);                             /* recycled blocks may hold poison */
	return p;
}

void *realloc(void *p, size_t n)
{
	if (!p) return do_malloc(n);
	if (n == 0) { free(p); return NULL; }
	size_t have = usable(p);
	if (n == have) return p;
	void *q = do_malloc(n);
	if (!q) return NULL;
	memcpy(q, p, n < have ? n : have);
	free(p);
	return q;
}

/* in init(), with CANARY: */
	int fd = open("/dev/urandom", O_RDONLY);          /* an attacker must not know the canary */
	if (fd >= 0) { (void)!read(fd, &secret, sizeof secret); close(fd); }
