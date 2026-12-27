/* stress.c: hammer any malloc with 4 threads of random malloc, calloc, realloc,
 * posix_memalign and free, including frees of blocks another thread allocated.
 * Every block is filled with a pattern that is checked before it is freed. */
#include <malloc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SLOTS 4096
#define THREADS 4
#define OPS 2000000
static struct slot { pthread_mutex_t m; unsigned char *p; size_t n; unsigned char tag; } slot[SLOTS];
static long failures;

static size_t pick(unsigned *r)
{
	*r = *r * 1103515245 + 12345; unsigned x = *r >> 4;
	switch (x % 10) {
	case 0: return 0;                          /* malloc(0) must work too */
	case 1: case 2: case 3: case 4: return x % 64;
	case 5: case 6: case 7: return x % 2048;
	case 8: return x % 70000;
	default: return x % 300000;                /* large: own mapping */
	}
}

static void check(struct slot *s)
{
	for (size_t i = 0; i < s->n; i++)
		if (s->p[i] != s->tag) { __sync_fetch_and_add(&failures, 1); fprintf(stderr, "corrupt byte %zu of %zu\n", i, s->n); return; }
}

static void *worker(void *arg)
{
	unsigned r = (unsigned)(uintptr_t)arg * 7919;
	for (int op = 0; op < OPS; op++) {
		r = r * 1103515245 + 12345;
		struct slot *s = &slot[(r >> 8) % SLOTS];
		pthread_mutex_lock(&s->m);
		if (s->p) {
			check(s);
			if ((r >> 3) % 3 == 0) {               /* realloc it, keeping the prefix */
				size_t n = pick(&r);
				unsigned char *q = realloc(s->p, n);
				if (n && !q) { failures++; pthread_mutex_unlock(&s->m); continue; }
				size_t keep = n < s->n ? n : s->n;
				for (size_t i = 0; i < keep; i++) if (q[i] != s->tag) { __sync_fetch_and_add(&failures, 1); break; }
				s->p = n ? q : NULL; s->n = n;
				if (q) memset(q, s->tag, n);
			} else { free(s->p); s->p = NULL; }
		} else {
			size_t n = pick(&r); unsigned kind = (r >> 5) % 4;
			s->tag = (unsigned char)(r >> 16);
			if (kind == 0) {                       /* calloc: must be zero */
				s->p = calloc(1, n);
				for (size_t i = 0; i < n; i++) if (s->p[i]) { __sync_fetch_and_add(&failures, 1); break; }
			} else if (kind == 1) {                /* aligned */
				size_t align = (size_t)16 << ((r >> 9) % 9);   /* 16 .. 4096 */
				void *p; if (posix_memalign(&p, align, n)) { failures++; pthread_mutex_unlock(&s->m); continue; }
				if ((uintptr_t)p % align) __sync_fetch_and_add(&failures, 1);
				s->p = p;
			} else s->p = malloc(n);
			if (!s->p) { __sync_fetch_and_add(&failures, 1); pthread_mutex_unlock(&s->m); continue; }
			if ((uintptr_t)s->p % 16) __sync_fetch_and_add(&failures, 1);       /* malloc must align to 16 */
			if (malloc_usable_size(s->p) < n) __sync_fetch_and_add(&failures, 1);
			s->n = n; memset(s->p, s->tag, n);
		}
		pthread_mutex_unlock(&s->m);
		if (op % 500000 == 0 && (uintptr_t)arg == 0 && fork() == 0) {          /* fork while others hold locks */
			void *p = malloc(100); free(p); _exit(0);
		}
	}
	return NULL;
}

int main(void)
{
	for (int i = 0; i < SLOTS; i++) pthread_mutex_init(&slot[i].m, NULL);
	pthread_t t[THREADS];
	for (long i = 0; i < THREADS; i++) pthread_create(&t[i], NULL, worker, (void *)i);
	for (int i = 0; i < THREADS; i++) pthread_join(t[i], NULL);
	for (int i = 0; i < SLOTS; i++) if (slot[i].p) { check(&slot[i]); free(slot[i].p); }
	printf("%d threads x %d operations: %ld failures\n", THREADS, OPS, failures);
	return failures != 0;
}
