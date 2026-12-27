/* mymalloc.c: a complete malloc replacement, small enough to read in one sitting.
 *
 *   gcc -O2 -fno-builtin -fPIC -shared -o libmymalloc.so mymalloc.c -lpthread
 *   LD_PRELOAD=./libmymalloc.so some-program
 *
 * Every block starts with a 16-byte header, so free() and realloc() know what
 * they are holding. Small requests (up to 64 KiB with the header) come from
 * segregated free lists, one per size class, carved out of 1 MiB regions.
 * Larger ones get their own mmap. One lock protects the small-object lists;
 * per-thread caches are Lab 8's subject. Aligned requests over-allocate and
 * leave a header that points back to the real block.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define MAGIC   0xA110CA7Eu
#define HDR     16
enum { SMALL = 1, LARGE = 2, ALIGNED = 3 };

struct header { uint32_t magic, kind; uint64_t val; };  /* val: class, mmap length, or offset */

static const uint32_t class_size[] = {                  /* total chunk sizes, header included */
	32, 48, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 448, 512, 640, 768, 896, 1024,
	1280, 1536, 1792, 2048, 2560, 3072, 3584, 4096, 5120, 6144, 7168, 8192, 10240, 12288,
	14336, 16384, 20480, 24576, 28672, 32768, 40960, 49152, 57344, 65536 };
#define NCLASS (sizeof class_size / sizeof class_size[0])
#define REGION (1 << 20)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void *freelist[NCLASS];
static char *carve, *carve_end;                         /* the current region */

static void die(const char *msg) { (void)!write(2, msg, strlen(msg)); abort(); }

static int class_of(size_t total)                       /* smallest class that fits */
{
	int lo = 0, hi = NCLASS - 1;
	while (lo < hi) { int mid = (lo + hi) / 2; if (class_size[mid] >= total) hi = mid; else lo = mid + 1; }
	return lo;
}

static void *small_alloc(int c)
{
	pthread_mutex_lock(&lock);
	void *p = freelist[c];
	if (p) freelist[c] = *(void **)((char *)p + HDR);   /* link lives in the payload */
	else {
		if (carve_end - carve < class_size[c]) {        /* new region; the tail of the old one is lost */
			char *r = mmap(NULL, REGION, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
			if (r == MAP_FAILED) { pthread_mutex_unlock(&lock); return NULL; }
			carve = r; carve_end = r + REGION;
		}
		p = carve; carve += class_size[c];
	}
	pthread_mutex_unlock(&lock);
	struct header *h = p; h->magic = MAGIC; h->kind = SMALL; h->val = c;
	return (char *)p + HDR;
}

static struct header *header_of(void *p)
{
	struct header *h = (struct header *)((char *)p - HDR);
	if (h->magic != MAGIC) die("mymalloc: free() of a pointer it did not allocate, or corrupted header\n");
	return h;
}

/* Internal calls go through do_malloc(): the public malloc() is declared in <stdlib.h>
 * with __attribute__((malloc)), and GCC would then treat reading our own header just
 * before the returned pointer as an out-of-bounds access. */
static void *do_malloc(size_t n)
{
	if (n > SIZE_MAX - 2 * 4096) { errno = ENOMEM; return NULL; }
	size_t total = n + HDR;
	if (total <= class_size[NCLASS - 1]) {
		void *p = small_alloc(class_of(total));
		if (!p) errno = ENOMEM;
		return p;
	}
	size_t len = (total + 4095) & ~(size_t)4095;
	char *m = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (m == MAP_FAILED) { errno = ENOMEM; return NULL; }
	struct header *h = (struct header *)m; h->magic = MAGIC; h->kind = LARGE; h->val = len;
	return m + HDR;
}

void *malloc(size_t n) { return do_malloc(n); }

void free(void *p)
{
	if (!p) return;
	struct header *h = header_of(p);
	if (h->kind == ALIGNED) { h->magic = 0; free((char *)p - h->val); return; }
	if (h->kind == LARGE) { munmap(h, h->val); return; }
	if (h->kind != SMALL) die("mymalloc: corrupted header\n");
	h->magic = 0;                                       /* a second free() of this block will now die */
	int c = h->val;
	pthread_mutex_lock(&lock);
	*(void **)p = freelist[c]; freelist[c] = h;
	pthread_mutex_unlock(&lock);
}

static size_t usable(void *p)
{
	struct header *h = header_of(p);
	if (h->kind == SMALL) return class_size[h->val] - HDR;
	if (h->kind == LARGE) return h->val - HDR;
	struct header *real = header_of((char *)p - h->val);        /* ALIGNED: what is left after p */
	size_t real_usable = real->kind == SMALL ? class_size[real->val] - HDR : real->val - HDR;
	return real_usable - h->val;
}

size_t malloc_usable_size(void *p) { return p ? usable(p) : 0; }

void *calloc(size_t a, size_t b)
{
	size_t n;
	if (__builtin_mul_overflow(a, b, &n)) { errno = ENOMEM; return NULL; }
	void *p = do_malloc(n);
	if (p && header_of(p)->kind == SMALL) memset(p, 0, n);      /* fresh mmap memory is already zero */
	return p;
}

void *realloc(void *p, size_t n)
{
	if (!p) return do_malloc(n);
	if (n == 0) { free(p); return NULL; }
	size_t have = usable(p);
	if (n <= have && (n >= have / 2 || have <= 64)) return p;   /* fits and wouldn't waste half */
	void *q = do_malloc(n);
	if (!q) return NULL;
	memcpy(q, p, n < have ? n : have);
	free(p);
	return q;
}

int posix_memalign(void **out, size_t align, size_t n)
{
	if (align < sizeof(void *) || (align & (align - 1))) return EINVAL;
	if (align <= 16) { void *p = do_malloc(n); if (!p) return ENOMEM; *out = p; return 0; }
	if (n > SIZE_MAX - align - HDR) return ENOMEM;
	char *raw = do_malloc(n + align + HDR);
	if (!raw) return ENOMEM;
	char *p = (char *)(((uintptr_t)raw + HDR + align - 1) & ~(uintptr_t)(align - 1));
	struct header *h = (struct header *)(p - HDR);
	h->magic = MAGIC; h->kind = ALIGNED; h->val = p - raw;
	*out = p;
	return 0;
}

void *aligned_alloc(size_t align, size_t n) { void *p; int e = posix_memalign(&p, align, n); if (e) { errno = e; return NULL; } return p; }
void *memalign(size_t align, size_t n) { return aligned_alloc(align, n); }
void *valloc(size_t n) { return aligned_alloc(4096, n); }
void *pvalloc(size_t n) { return aligned_alloc(4096, (n + 4095) & ~(size_t)4095); }

/* fork() in a threaded program must not leave the child with a lock held by a thread that no longer exists */
static void prepare(void) { pthread_mutex_lock(&lock); }
static void parent(void) { pthread_mutex_unlock(&lock); }
static void child(void) { pthread_mutex_init(&lock, NULL); }
__attribute__((constructor)) static void init(void) { pthread_atfork(prepare, parent, child); }
