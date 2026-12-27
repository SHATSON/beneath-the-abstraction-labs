/* crashtest.c - crash-consistency testing for tinyfs.
 * For each operation and write order, record every block write and flush the operation
 * makes, rebuild every disk state a crash could leave, and check each one with fsck plus
 * a check of what a user would see. Two disk models:
 *   in-order: writes reach the disk in the order issued; a crash keeps a prefix
 *   reorder:  between two flushes the disk may persist any subset of the writes */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../lab09/tfs.h"

#define NBLOCKS 256
#define IMGSIZE (NBLOCKS * TFS_BSIZE)
#define MAXW 128

struct wlog { int n, nflush; uint32_t blk[MAXW]; int epoch[MAXW]; uint8_t (*data)[TFS_BSIZE]; };

static void rec_write(void *ctx, uint32_t blk, const uint8_t *data)
{
	struct wlog *w = ctx;
	if (w->n == MAXW) { fprintf(stderr, "too many writes\n"); exit(1); }
	w->blk[w->n] = blk;
	w->epoch[w->n] = w->nflush;
	memcpy(w->data[w->n], data, TFS_BSIZE);
	w->n++;
}
static void rec_flush(void *ctx) { ((struct wlog *)ctx)->nflush++; }

static struct tfs fs;			/* big: keep it out of the stack */
static uint8_t base[IMGSIZE], work[IMGSIZE], worst_img[IMGSIZE];
static int verbose;
static char content[100000];

enum op { OP_CREATE, OP_REMOVE, OP_MKDIR, OP_BIG };
static const char *opname[] = { "create /docs/new.txt (dir grows)", "rm /victim.txt", "mkdir /sub", "put /big.bin (100 KB, indirect)" };

static void must(int r, const char *what) { if (r < 0) { fprintf(stderr, "%s failed: %d\n", what, r); exit(1); } }

static void make_base(void)
{
	char name[64];
	must(tfs_mkfs(-1, base, NBLOCKS), "mkfs");
	must(tfs_open(&fs, -1, base, ORDER_JOURNAL), "open");
	must(tfs_create(&fs, "/docs", 1), "mkdir");
	tfs_sync(&fs);
	for (int i = 0; i < (int)TFS_DIRENTS_PER_BLOCK; i++) {	/* exactly fill /docs's first block */
		snprintf(name, sizeof name, "/docs/f%d", i);
		int ino = tfs_create(&fs, name, 0);
		must(ino, "create");
		must(tfs_write_file(&fs, ino, "x", 1), "write");
		tfs_sync(&fs);
	}
	int ino = tfs_create(&fs, "/victim.txt", 0);
	must(tfs_write_file(&fs, ino, content, 10000), "victim");
	tfs_sync(&fs);
}

static void run_op(enum op op)
{
	int ino;
	switch (op) {
	case OP_CREATE: ino = tfs_create(&fs, "/docs/new.txt", 0); must(ino, "create");
			must(tfs_write_file(&fs, ino, content, 5000), "write"); break;
	case OP_REMOVE: must(tfs_unlink(&fs, "/victim.txt"), "rm"); break;
	case OP_MKDIR:  must(tfs_create(&fs, "/sub", 1), "mkdir"); break;
	case OP_BIG:    ino = tfs_create(&fs, "/big.bin", 0); must(ino, "create");
			must(tfs_write_file(&fs, ino, content, 100000), "write"); break;
	}
	tfs_sync(&fs);
}

/* what would a user see? 0 = old state or new state (fine), 1 = something in between */
static int user_view_bad(enum op op)
{
	static char buf[100000];
	struct tfs_inode in;
	const char *path = op == OP_CREATE ? "/docs/new.txt" : op == OP_BIG ? "/big.bin" : NULL;
	if (path) {
		int ino = tfs_lookup(&fs, path);
		if (ino < 0) return 0;				/* not there yet: the old state */
		if (tfs_get_inode(&fs, ino, &in)) return 1;
		long want = op == OP_CREATE ? 5000 : 100000;
		if (in.size != want) return 1;			/* half-created */
		tfs_read_file(&fs, ino, buf, in.size);
		return memcmp(buf, content, want) != 0;	/* named, but the data never arrived */
	}
	return 0;
}

enum { OK, LEAK, BAD_VIEW, ERROR, NKIND };
static const char *kindname[] = { "ok", "leak", "garbage", "ERROR" };

static int check_state(enum op op, int verbose)
{
	fs.quiet = 1;
	if (tfs_open(&fs, -1, work, ORDER_JOURNAL)) return ERROR;	/* replays a committed journal */
	int r = tfs_fsck(&fs, verbose);
	if (r >= 1000) return ERROR;
	if (user_view_bad(op)) return BAD_VIEW;
	return r ? LEAK : OK;
}

static void apply(struct wlog *w, int e, unsigned long long subset, int nsub, int *idx)
{
	memcpy(work, base, IMGSIZE);
	for (int i = 0; i < w->n && w->epoch[i] < e; i++)
		memcpy(work + (size_t)w->blk[i] * TFS_BSIZE, w->data[i], TFS_BSIZE);
	for (int j = 0; j < nsub; j++)
		if (subset >> j & 1)
			memcpy(work + (size_t)w->blk[idx[j]] * TFS_BSIZE, w->data[idx[j]], TFS_BSIZE);
}

static void test(enum op op, enum tfs_order order, int barriers, int reorder)
{
	static uint8_t data[MAXW][TFS_BSIZE];
	struct wlog w = { .data = data };
	int count[NKIND] = { 0 }, worst = OK, states = 0;
	char example[1024] = "";

	memcpy(work, base, IMGSIZE);
	tfs_open(&fs, -1, work, order);
	fs.barriers = barriers;
	fs.on_write = rec_write;
	fs.on_flush = rec_flush;
	fs.ctx = &w;
	run_op(op);
	fs.on_write = NULL;
	fs.on_flush = NULL;

	if (!reorder) {				/* every prefix */
		for (int k = 0; k <= w.n; k++) {
			memcpy(work, base, IMGSIZE);
			for (int i = 0; i < k; i++)
				memcpy(work + (size_t)w.blk[i] * TFS_BSIZE, w.data[i], TFS_BSIZE);
			int kind = check_state(op, 0);
			count[kind]++; states++;
			if (kind > worst) { memcpy(worst_img, work, IMGSIZE); worst = kind; snprintf(example, sizeof example, "after %d of %d writes", k, w.n); }
		}
	} else {				/* each epoch: all earlier epochs + any subset of this one */
		for (int e = 0; e <= w.nflush; e++) {
			int idx[MAXW], nsub = 0;
			for (int i = 0; i < w.n; i++)
				if (w.epoch[i] == e) idx[nsub++] = i;
			if (nsub > 60) { fprintf(stderr, "epoch too large\n"); exit(1); }
			int exhaustive = nsub <= 16;		/* else: 20000 random subsets */
			unsigned long long total = exhaustive ? 1ULL << nsub : 20000;
			srand(12345);
			for (unsigned long long t = 0; t < total; t++) {
				unsigned long long s = exhaustive ? t :
					((unsigned long long)rand() << 31 | rand()) & ((1ULL << nsub) - 1);
				apply(&w, e, s, nsub, idx);
				int kind = check_state(op, 0);
				count[kind]++; states++;
				if (kind > worst) {
					apply(&w, e, s, nsub, idx);	/* again: the check replayed into work */
					memcpy(worst_img, work, IMGSIZE);
					worst = kind;
					int l = snprintf(example, sizeof example, "epoch %d, persisted {", e);
					for (int j = 0; j < nsub && l < 900; j++)
						if (s >> j & 1) l += snprintf(example + l, sizeof example - l, " %u", w.blk[idx[j]]);
					l += snprintf(example + l, sizeof example - l, " } of %d writes", nsub);
				}
			}
		}
	}
	printf("  %-9s %-11s %-9s %3d writes %2d flushes %5d states:", order == ORDER_ASCENDING ? "ascending" :
	       order == ORDER_CAREFUL ? "careful" : "journal", barriers ? "barriers" : "no barriers",
	       reorder ? "reorder" : "in-order", w.n, w.nflush, states);
	for (int k = 0; k < NKIND; k++)
		if (count[k]) printf(" %d %s", count[k], kindname[k]);
	printf("\n");
	if (worst >= BAD_VIEW) {
		printf("      worst (%s): %s\n", kindname[worst], example);
		if (verbose) {
			memcpy(work, worst_img, IMGSIZE);
			fs.quiet = 1;
			tfs_open(&fs, -1, work, ORDER_JOURNAL);
			tfs_fsck(&fs, 1);
		}
	}
}

int main(int argc, char **argv)
{
	verbose = argc > 1 && !strcmp(argv[1], "-v");
	for (int i = 0; i < (int)sizeof content; i++)
		content[i] = 'A' + i % 26;
	make_base();
	for (int op = 0; op < 4; op++) {
		printf("%s\n", opname[op]);
		test(op, ORDER_ASCENDING, 1, 0);
		test(op, ORDER_CAREFUL, 1, 0);
		test(op, ORDER_JOURNAL, 1, 0);
		test(op, ORDER_CAREFUL, 0, 1);
		test(op, ORDER_CAREFUL, 1, 1);
		test(op, ORDER_JOURNAL, 0, 1);
		test(op, ORDER_JOURNAL, 1, 1);
	}
	return 0;
}
