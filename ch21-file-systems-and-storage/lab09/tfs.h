/* tfs.h - the tinyfs library: a block cache, the file-system operations, fsck, and
 * three ways of writing a transaction's dirty blocks to the device. */
#ifndef TFS_H
#define TFS_H
#include <stddef.h>
#include <stdint.h>
#include "tfs_format.h"

enum tfs_order { ORDER_ASCENDING, ORDER_CAREFUL, ORDER_JOURNAL };
/* what a cached block holds, which decides when CAREFUL writes it */
enum tfs_btype { B_SUPER, B_BITMAP, B_INODE, B_NEW, B_DIR, B_FILEDATA };

#define TFS_CACHE 256
struct tfs_buf { uint32_t blk; int type, dirty, valid; uint8_t data[TFS_BSIZE]; };

struct tfs {
	int fd;				/* the image file, or -1 if the image is in memory */
	uint8_t *mem;			/* in-memory image (crash harness) */
	struct tfs_super sb;
	enum tfs_order order;
	int removing;			/* the current operation frees things (CAREFUL order) */
	struct tfs_buf cache[TFS_CACHE];
	/* called for every block write, in order: the crash harness records them */
	void (*on_write)(void *ctx, uint32_t blk, const uint8_t *data);
	void (*on_flush)(void *ctx);	/* ...and every flush (write barrier) */
	void *ctx;
	int barriers;			/* issue flushes between dependent writes (default 1) */
	int quiet;			/* don't report journal replays */
};

int  tfs_mkfs(int fd, uint8_t *mem, uint32_t nblocks);
int  tfs_open(struct tfs *fs, int fd, uint8_t *mem, enum tfs_order order);	/* replays the journal */
int  tfs_sync(struct tfs *fs);			/* end of a transaction: write dirty blocks */
int  tfs_lookup(struct tfs *fs, const char *path);	/* inode number, or -errno */
int  tfs_create(struct tfs *fs, const char *path, int dir);	/* new empty file or directory */
int  tfs_write_file(struct tfs *fs, int ino, const void *data, uint32_t len);
long tfs_read_file(struct tfs *fs, int ino, void *buf, uint32_t len);
int  tfs_unlink(struct tfs *fs, const char *path);	/* a file, or an empty directory */
int  tfs_get_inode(struct tfs *fs, int ino, struct tfs_inode *out);
typedef void (*tfs_dir_cb)(void *ctx, const char *name, int ino, const struct tfs_inode *in);
int  tfs_readdir(struct tfs *fs, int ino, tfs_dir_cb cb, void *ctx);
/* check consistency; returns errors*1000 + leaks, and prints findings if verbose */
int  tfs_fsck(struct tfs *fs, int verbose);
#endif
