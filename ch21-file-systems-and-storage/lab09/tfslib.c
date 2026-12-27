/* tfslib.c - the tinyfs library. Every operation reads and modifies blocks in a cache;
 * tfs_sync() then writes the dirty blocks, in the order chosen by fs->order:
 *   ASCENDING  by block number: what a naive cache flush does
 *   CAREFUL    dependency order: allocate before use, unlink before free
 *   JOURNAL    metadata to the journal, commit, then home locations (data written first)
 * Assumes a little-endian host, like the format. */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "tfs.h"

/* ---- the device: an image file or a memory buffer ---- */

static void dev_read(struct tfs *fs, uint32_t blk, void *buf)
{
	if (fs->mem)
		memcpy(buf, fs->mem + (size_t)blk * TFS_BSIZE, TFS_BSIZE);
	else if (pread(fs->fd, buf, TFS_BSIZE, (off_t)blk * TFS_BSIZE) != TFS_BSIZE)
		memset(buf, 0, TFS_BSIZE);
}

static void dev_write(struct tfs *fs, uint32_t blk, const void *buf)
{
	if (fs->on_write)
		fs->on_write(fs->ctx, blk, buf);
	if (fs->mem)
		memcpy(fs->mem + (size_t)blk * TFS_BSIZE, buf, TFS_BSIZE);
	else if (pwrite(fs->fd, buf, TFS_BSIZE, (off_t)blk * TFS_BSIZE) != TFS_BSIZE)
		perror("tfs: pwrite");
}

/* a write barrier: everything written before it is durable before anything written after it */
static void dev_flush(struct tfs *fs)
{
	if (!fs->barriers)
		return;
	if (fs->on_flush)
		fs->on_flush(fs->ctx);
	if (!fs->mem)
		fsync(fs->fd);
}

/* ---- the block cache ---- */

static struct tfs_buf *bread(struct tfs *fs, uint32_t blk)
{
	struct tfs_buf *free_slot = NULL;
	for (int i = 0; i < TFS_CACHE; i++) {
		if (fs->cache[i].valid && fs->cache[i].blk == blk)
			return &fs->cache[i];
		if (!fs->cache[i].valid && !free_slot)
			free_slot = &fs->cache[i];
	}
	if (!free_slot) {
		fprintf(stderr, "tfs: block cache full\n");
		exit(1);
	}
	free_slot->valid = 1;
	free_slot->dirty = 0;
	free_slot->blk = blk;
	dev_read(fs, blk, free_slot->data);
	return free_slot;
}

static void bdirty(struct tfs_buf *b, int type)
{
	if (!b->dirty || type < b->type)	/* B_NEW wins over B_DIR for a fresh block */
		b->type = type;
	b->dirty = 1;
}

/* ---- allocation ---- */

static int bitmap_test(struct tfs *fs, uint32_t blk)
{
	return bread(fs, 1)->data[blk / 8] >> (blk % 8) & 1;
}

static void bitmap_set(struct tfs *fs, uint32_t blk, int on)
{
	struct tfs_buf *b = bread(fs, 1);
	if (on)
		b->data[blk / 8] |= 1 << (blk % 8);
	else
		b->data[blk / 8] &= ~(1 << (blk % 8));
	bdirty(b, B_BITMAP);
}

static uint32_t balloc(struct tfs *fs, int type)	/* a zeroed block, or 0 if full */
{
	for (uint32_t blk = fs->sb.data_start; blk < fs->sb.nblocks; blk++) {
		if (!bitmap_test(fs, blk)) {
			bitmap_set(fs, blk, 1);
			struct tfs_buf *b = bread(fs, blk);
			memset(b->data, 0, TFS_BSIZE);
			bdirty(b, type);
			return blk;
		}
	}
	return 0;
}

static struct tfs_inode *iget(struct tfs *fs, int ino, struct tfs_buf **bp)
{
	struct tfs_buf *b = bread(fs, fs->sb.inode_start + ino / TFS_INODES_PER_BLOCK);
	if (bp)
		*bp = b;
	return (struct tfs_inode *)b->data + ino % TFS_INODES_PER_BLOCK;
}

static int ialloc(struct tfs *fs, int mode)
{
	for (uint32_t ino = TFS_ROOT_INO + 1; ino < fs->sb.ninodes; ino++) {
		struct tfs_buf *b;
		struct tfs_inode *in = iget(fs, ino, &b);
		if (!in->mode) {
			memset(in, 0, sizeof *in);
			in->mode = mode;
			in->nlink = 1;
			in->mtime = time(NULL);
			bdirty(b, B_INODE);
			return ino;
		}
	}
	return -ENOSPC;
}

/* the block holding byte offset off of a file; allocate it (and the indirect block) if asked */
static uint32_t bmap(struct tfs *fs, int ino, uint32_t off, int alloc, int type)
{
	struct tfs_buf *ib;
	struct tfs_inode *in = iget(fs, ino, &ib);
	uint32_t n = off / TFS_BSIZE, blk;

	if (n < TFS_NDIRECT) {
		if (!in->direct[n] && alloc) {
			blk = balloc(fs, type);
			in = iget(fs, ino, &ib);
			in->direct[n] = blk;
			bdirty(ib, B_INODE);
		}
		return in->direct[n];
	}
	n -= TFS_NDIRECT;
	if (n >= TFS_PER_INDIRECT)
		return 0;
	if (!in->indirect) {
		if (!alloc)
			return 0;
		blk = balloc(fs, B_NEW);
		in = iget(fs, ino, &ib);
		in->indirect = blk;
		bdirty(ib, B_INODE);
	}
	struct tfs_buf *xb = bread(fs, in->indirect);
	uint32_t *ptrs = (uint32_t *)xb->data;
	if (!ptrs[n] && alloc) {
		blk = balloc(fs, type);
		xb = bread(fs, in->indirect);
		ptrs = (uint32_t *)xb->data;
		ptrs[n] = blk;
		bdirty(xb, B_NEW);	/* an indirect block is metadata, written before the inode */
	}
	return ptrs[n];
}

static void ifree_blocks(struct tfs *fs, struct tfs_inode *in)
{
	uint32_t nblk = (in->size + TFS_BSIZE - 1) / TFS_BSIZE;
	for (uint32_t i = 0; i < nblk && i < TFS_NDIRECT; i++)
		if (in->direct[i])
			bitmap_set(fs, in->direct[i], 0);
	if (in->indirect) {
		uint32_t *ptrs = (uint32_t *)bread(fs, in->indirect)->data;
		for (uint32_t i = 0; i + TFS_NDIRECT < nblk && i < TFS_PER_INDIRECT; i++)
			if (ptrs[i])
				bitmap_set(fs, ptrs[i], 0);
		bitmap_set(fs, in->indirect, 0);
	}
}

/* ---- directories ---- */

static int dir_find(struct tfs *fs, int dino, const char *name, struct tfs_buf **bp, int *slot)
{
	struct tfs_inode in = *iget(fs, dino, NULL);
	for (uint32_t off = 0; off < in.size; off += TFS_BSIZE) {
		struct tfs_buf *b = bread(fs, bmap(fs, dino, off, 0, 0));
		struct tfs_dirent *de = (struct tfs_dirent *)b->data;
		for (int i = 0; i < (int)TFS_DIRENTS_PER_BLOCK; i++) {
			if (de[i].ino && !strncmp(de[i].name, name, TFS_NAME_LEN)) {
				if (bp) *bp = b;
				if (slot) *slot = i;
				return de[i].ino;
			}
		}
	}
	return -ENOENT;
}

static int dir_add(struct tfs *fs, int dino, const char *name, int ino)
{
	struct tfs_inode *in = iget(fs, dino, NULL);
	uint32_t off;
	for (off = 0; off < in->size; off += TFS_BSIZE) {
		struct tfs_buf *b = bread(fs, bmap(fs, dino, off, 0, 0));
		struct tfs_dirent *de = (struct tfs_dirent *)b->data;
		for (int i = 0; i < (int)TFS_DIRENTS_PER_BLOCK; i++) {
			if (!de[i].ino) {
				de[i].ino = ino;
				snprintf(de[i].name, sizeof de[i].name, "%s", name);
				bdirty(b, B_DIR);
				return 0;
			}
		}
		in = iget(fs, dino, NULL);
	}
	/* directory full: grow it by one block */
	uint32_t blk = bmap(fs, dino, off, 1, B_NEW);
	if (!blk)
		return -ENOSPC;
	struct tfs_buf *ib;
	in = iget(fs, dino, &ib);
	in->size = off + TFS_BSIZE;
	/* Growing the directory's size is what makes the new block, and the entry in it,
	 * visible: in CAREFUL order it must go after the new file's inode, like a dirent.
	 * (Found by the crash harness of Lab 11.) */
	bdirty(ib, B_INODE);
	ib->type = B_DIR;
	struct tfs_buf *b = bread(fs, blk);
	struct tfs_dirent *de = (struct tfs_dirent *)b->data;
	de[0].ino = ino;
	snprintf(de[0].name, sizeof de[0].name, "%s", name);
	bdirty(b, B_NEW);
	return 0;
}

/* split "/a/b/c" into the parent's inode and "c" */
static int lookup_parent(struct tfs *fs, const char *path, char *last)
{
	char buf[1024];
	snprintf(buf, sizeof buf, "%s", path);
	char *slash = strrchr(buf, '/');
	if (!slash || !slash[1] || strlen(slash + 1) > TFS_NAME_LEN)
		return -EINVAL;
	strcpy(last, slash + 1);
	*slash = 0;
	return buf[0] ? tfs_lookup(fs, buf) : TFS_ROOT_INO;
}
