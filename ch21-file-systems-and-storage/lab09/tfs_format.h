/* tfs_format.h - the on-disk format of tinyfs, shared by the user-space tools (Lab 9),
 * the crash harness (Lab 11) and the kernel module (Lab 10). All fields little-endian.
 *
 *   block 0              superblock
 *   block 1              data-block bitmap (one bit per block of the device)
 *   blocks 2..2+IB-1     inode table, 64 inodes per block; inode 1 is the root directory
 *   blocks J..J+JB-1     journal: a header block, then up to JB-1 logged blocks
 *   blocks D..           data: file contents, directory entries, indirect blocks
 */
#ifndef TFS_FORMAT_H
#define TFS_FORMAT_H
#ifdef __KERNEL__
#include <linux/types.h>
typedef __le32 tfs32; typedef __le16 tfs16;
#else
#include <stdint.h>
typedef uint32_t tfs32; typedef uint16_t tfs16;
#endif

#define TFS_MAGIC		0x31534654	/* "TFS1" */
#define TFS_JMAGIC		0x4c4e524a	/* "JRNL" */
#define TFS_BSIZE		4096
#define TFS_NDIRECT		12
#define TFS_PER_INDIRECT	(TFS_BSIZE / 4)
#define TFS_INODES_PER_BLOCK	(TFS_BSIZE / sizeof(struct tfs_inode))
#define TFS_DIRENTS_PER_BLOCK	(TFS_BSIZE / sizeof(struct tfs_dirent))
#define TFS_NAME_LEN		27
#define TFS_ROOT_INO		1
#define TFS_JBLOCKS		32		/* journal: header + 31 logged blocks */

#define TFS_S_IFREG		0100000
#define TFS_S_IFDIR		0040000

struct tfs_super {
	tfs32 magic;
	tfs32 nblocks;		/* total blocks in the file system */
	tfs32 ninodes;
	tfs32 inode_start;	/* first inode-table block */
	tfs32 inode_blocks;
	tfs32 journal_start;
	tfs32 data_start;	/* first data block */
};

struct tfs_inode {		/* 64 bytes; mode 0 means free */
	tfs16 mode;
	tfs16 nlink;
	tfs32 size;
	tfs32 mtime;
	tfs32 direct[TFS_NDIRECT];
	tfs32 indirect;		/* a block of TFS_PER_INDIRECT block numbers */
};

struct tfs_dirent {		/* 32 bytes; ino 0 means an empty slot */
	tfs32 ino;
	char name[TFS_NAME_LEN + 1];
};

struct tfs_jheader {		/* journal block 0: a committed transaction, or nothing */
	tfs32 magic;		/* TFS_JMAGIC if a transaction is committed and not yet checkpointed */
	tfs32 count;		/* logged blocks that follow */
	tfs32 checksum;		/* over the logged blocks' contents and targets */
	tfs32 target[TFS_JBLOCKS - 1];	/* home location of each logged block */
};
#endif
