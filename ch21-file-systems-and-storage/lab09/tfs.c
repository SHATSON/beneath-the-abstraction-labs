/* tfs.c - command-line tools for tinyfs images.
 *   tfs mkfs IMG BLOCKS            tfs ls IMG [PATH]        tfs fsck IMG
 *   tfs put IMG HOSTFILE PATH      tfs get IMG PATH         tfs stat IMG
 *   tfs mkdir IMG PATH             tfs rm IMG PATH
 * -o ascending|careful|journal chooses how a transaction's blocks are written (default journal). */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "tfs.h"

static void show(void *ctx, const char *name, int ino, const struct tfs_inode *in)
{
	(void)ctx;
	char when[32];
	time_t t = in->mtime;
	strftime(when, sizeof when, "%Y-%m-%d %H:%M", gmtime(&t));
	printf("%c %4d %8u %s %s%s\n", in->mode & TFS_S_IFDIR ? 'd' : '-', ino, in->size, when, name,
	       in->mode & TFS_S_IFDIR ? "/" : "");
}

static int fail(const char *what, int err)
{
	fprintf(stderr, "tfs: %s: %s\n", what, strerror(-err));
	return 1;
}

int main(int argc, char **argv)
{
	enum tfs_order order = ORDER_JOURNAL;
	int opt;
	while ((opt = getopt(argc, argv, "o:")) != -1) {
		if (!strcmp(optarg, "ascending")) order = ORDER_ASCENDING;
		else if (!strcmp(optarg, "careful")) order = ORDER_CAREFUL;
		else if (!strcmp(optarg, "journal")) order = ORDER_JOURNAL;
		else { fprintf(stderr, "unknown order %s\n", optarg); return 2; }
	}
	argc -= optind; argv += optind;
	if (argc < 2) {
		fprintf(stderr, "usage: tfs [-o ascending|careful|journal] mkfs|ls|put|get|mkdir|rm|fsck|stat IMG ...\n");
		return 2;
	}
	const char *cmd = argv[0], *img = argv[1];

	if (!strcmp(cmd, "mkfs")) {
		int fd = open(img, O_RDWR | O_CREAT | O_TRUNC, 0644);
		uint32_t n = argc > 2 ? atoi(argv[2]) : 1024;
		int err = fd < 0 ? -errno : tfs_mkfs(fd, NULL, n);
		if (err) return fail("mkfs", err);
		printf("%s: %u blocks of %d bytes\n", img, n, TFS_BSIZE);
		return 0;
	}

	struct tfs *fs = calloc(1, sizeof *fs);
	int fd = open(img, O_RDWR);
	if (fd < 0) { perror(img); return 1; }
	int err = tfs_open(fs, fd, NULL, order);
	if (err) return fail("not a tinyfs image", err);

	if (!strcmp(cmd, "stat")) {
		struct tfs_super *sb = &fs->sb;
		printf("blocks %u, inodes %u, inode table %u-%u, journal %u-%u, data %u-%u\n", sb->nblocks,
		       sb->ninodes, sb->inode_start, sb->inode_start + sb->inode_blocks - 1, sb->journal_start,
		       sb->data_start - 1, sb->data_start, sb->nblocks - 1);
		return 0;
	}
	if (!strcmp(cmd, "fsck")) {
		int r = tfs_fsck(fs, 1);
		printf("%s: %d errors, %d leaks%s\n", img, r / 1000, r % 1000, r ? "" : ": clean");
		return r >= 1000 ? 4 : r ? 1 : 0;
	}
	if (!strcmp(cmd, "ls")) {
		int ino = tfs_lookup(fs, argc > 2 ? argv[2] : "/");
		if (ino < 0) return fail("ls", ino);
		err = tfs_readdir(fs, ino, show, NULL);
		return err ? fail("ls", err) : 0;
	}
	if (!strcmp(cmd, "get") && argc > 2) {
		struct tfs_inode in;
		int ino = tfs_lookup(fs, argv[2]);
		if (ino < 0 || (err = tfs_get_inode(fs, ino, &in))) return fail(argv[2], ino < 0 ? ino : err);
		char *buf = malloc(in.size + 1);
		long n = tfs_read_file(fs, ino, buf, in.size);
		fwrite(buf, 1, n, stdout);
		return 0;
	}
	if (!strcmp(cmd, "put") && argc > 3) {
		FILE *f = fopen(argv[2], "rb");
		if (!f) { perror(argv[2]); return 1; }
		static char data[(TFS_NDIRECT + TFS_PER_INDIRECT) * TFS_BSIZE];
		size_t n = fread(data, 1, sizeof data, f);
		int ino = tfs_create(fs, argv[3], 0);
		if (ino < 0) return fail(argv[3], ino);
		if ((err = tfs_write_file(fs, ino, data, n))) return fail("write", err);
		return tfs_sync(fs) ? 1 : 0;
	}
	if (!strcmp(cmd, "mkdir") && argc > 2) {
		int ino = tfs_create(fs, argv[2], 1);
		if (ino < 0) return fail(argv[2], ino);
		return tfs_sync(fs) ? 1 : 0;
	}
	if (!strcmp(cmd, "rm") && argc > 2) {
		if ((err = tfs_unlink(fs, argv[2]))) return fail(argv[2], err);
		return tfs_sync(fs) ? 1 : 0;
	}
	fprintf(stderr, "tfs: bad command\n");
	return 2;
}
