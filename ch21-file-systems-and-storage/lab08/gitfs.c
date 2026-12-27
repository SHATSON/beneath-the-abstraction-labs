/* gitfs.c - a read-only FUSE file system that shows a Git repository's history as files.
 *   /HEAD                    symlink to commits/<sha of HEAD>
 *   /branches/<name>         symlink to ../commits/<sha>
 *   /commits/<sha>/...       the tree of that commit: directories, files, symlinks
 * usage: gitfs REPO MOUNTPOINT [fuse options]
 * build: gcc -O2 -Wall gitfs.c -o gitfs $(pkg-config --cflags --libs fuse3 libgit2) */
#define FUSE_USE_VERSION 31
#include <errno.h>
#include <fuse.h>
#include <git2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static git_repository *repo;
static const char *repo_path;

/* a path inside /commits/<sha>/rest: find the commit's tree, then the entry */
struct lookup {
	git_commit *commit;
	git_tree *root;
	git_tree_entry *entry;		/* NULL means the commit's root directory */
};

static void lookup_free(struct lookup *l)
{
	git_tree_entry_free(l->entry);
	git_tree_free(l->root);
	git_commit_free(l->commit);
}

static int lookup_commit_path(const char *path, struct lookup *l)	/* path after "/commits/" */
{
	char sha[GIT_OID_HEXSZ + 1];
	git_oid oid;
	const char *rest = strchr(path, '/');
	size_t n = rest ? (size_t)(rest - path) : strlen(path);

	memset(l, 0, sizeof *l);
	if (n != GIT_OID_HEXSZ)
		return -ENOENT;
	memcpy(sha, path, n);
	sha[n] = 0;
	if (git_oid_fromstr(&oid, sha) || git_commit_lookup(&l->commit, repo, &oid))
		return -ENOENT;
	if (git_commit_tree(&l->root, l->commit)) {
		lookup_free(l);
		return -EIO;
	}
	if (rest && rest[1] && git_tree_entry_bypath(&l->entry, l->root, rest + 1)) {
		lookup_free(l);
		return -ENOENT;
	}
	return 0;
}

static int branch_target(const char *name, char *buf, size_t size)
{
	git_reference *ref;
	if (git_branch_lookup(&ref, repo, name, GIT_BRANCH_LOCAL))
		return -ENOENT;
	snprintf(buf, size, "../commits/%s", git_oid_tostr_s(git_reference_target(ref)));
	git_reference_free(ref);
	return 0;
}

static int gitfs_getattr(const char *path, struct stat *st, struct fuse_file_info *fi)
{
	memset(st, 0, sizeof *st);
	st->st_nlink = 1;
	if (!strcmp(path, "/") || !strcmp(path, "/branches") || !strcmp(path, "/commits")) {
		st->st_mode = S_IFDIR | 0555;
		return 0;
	}
	if (!strcmp(path, "/HEAD")) {
		st->st_mode = S_IFLNK | 0777;
		st->st_size = strlen("commits/") + GIT_OID_HEXSZ;
		return 0;
	}
	if (!strncmp(path, "/branches/", 10)) {
		char t[128];
		if (branch_target(path + 10, t, sizeof t))
			return -ENOENT;
		st->st_mode = S_IFLNK | 0777;
		st->st_size = strlen(t);
		return 0;
	}
	if (strncmp(path, "/commits/", 9))
		return -ENOENT;

	struct lookup l;
	int err = lookup_commit_path(path + 9, &l);
	if (err)
		return err;
	st->st_mtime = git_commit_time(l.commit);	/* every file shows its commit's time */
	if (!l.entry) {
		st->st_mode = S_IFDIR | 0555;
	} else {
		git_filemode_t mode = git_tree_entry_filemode(l.entry);
		if (mode == GIT_FILEMODE_TREE) {
			st->st_mode = S_IFDIR | 0555;
		} else {
			git_blob *blob;
			if (git_blob_lookup(&blob, repo, git_tree_entry_id(l.entry))) {
				lookup_free(&l);
				return -EIO;
			}
			st->st_size = git_blob_rawsize(blob);
			st->st_mode = mode == GIT_FILEMODE_LINK ? S_IFLNK | 0777 :
				      mode == GIT_FILEMODE_BLOB_EXECUTABLE ? S_IFREG | 0555 : S_IFREG | 0444;
			git_blob_free(blob);
		}
	}
	lookup_free(&l);
	return 0;
}

static int gitfs_readdir(const char *path, void *buf, fuse_fill_dir_t fill, off_t off,
			 struct fuse_file_info *fi, enum fuse_readdir_flags flags)
{
	fill(buf, ".", NULL, 0, 0);
	fill(buf, "..", NULL, 0, 0);
	if (!strcmp(path, "/")) {
		fill(buf, "HEAD", NULL, 0, 0);
		fill(buf, "branches", NULL, 0, 0);
		fill(buf, "commits", NULL, 0, 0);
		return 0;
	}
	if (!strcmp(path, "/branches")) {
		git_branch_iterator *it;
		git_reference *ref;
		git_branch_t type;
		const char *name;
		git_branch_iterator_new(&it, repo, GIT_BRANCH_LOCAL);
		while (!git_branch_next(&ref, &type, it)) {
			git_branch_name(&name, ref);
			fill(buf, name, NULL, 0, 0);
			git_reference_free(ref);
		}
		git_branch_iterator_free(it);
		return 0;
	}
	if (!strcmp(path, "/commits")) {		/* every commit reachable from any branch */
		git_revwalk *walk;
		git_oid oid;
		git_revwalk_new(&walk, repo);
		git_revwalk_push_glob(walk, "refs/heads/*");
		while (!git_revwalk_next(&oid, walk))
			fill(buf, git_oid_tostr_s(&oid), NULL, 0, 0);
		git_revwalk_free(walk);
		return 0;
	}
	if (strncmp(path, "/commits/", 9))
		return -ENOENT;

	struct lookup l;
	git_tree *tree;
	int err = lookup_commit_path(path + 9, &l);
	if (err)
		return err;
	if (!l.entry) {
		tree = l.root;
	} else if (git_tree_entry_filemode(l.entry) != GIT_FILEMODE_TREE ||
		   git_tree_lookup(&tree, repo, git_tree_entry_id(l.entry))) {
		lookup_free(&l);
		return -ENOTDIR;
	}
	for (size_t i = 0; i < git_tree_entrycount(tree); i++)
		fill(buf, git_tree_entry_name(git_tree_entry_byindex(tree, i)), NULL, 0, 0);
	if (tree != l.root)
		git_tree_free(tree);
	lookup_free(&l);
	return 0;
}

static int gitfs_readlink(const char *path, char *buf, size_t size)
{
	if (!strcmp(path, "/HEAD")) {
		git_oid oid;
		if (git_reference_name_to_id(&oid, repo, "HEAD"))
			return -ENOENT;
		snprintf(buf, size, "commits/%s", git_oid_tostr_s(&oid));
		return 0;
	}
	if (!strncmp(path, "/branches/", 10))
		return branch_target(path + 10, buf, size);
	if (strncmp(path, "/commits/", 9))
		return -ENOENT;

	struct lookup l;
	git_blob *blob;
	int err = lookup_commit_path(path + 9, &l);
	if (err)
		return err;
	if (!l.entry || git_tree_entry_filemode(l.entry) != GIT_FILEMODE_LINK ||
	    git_blob_lookup(&blob, repo, git_tree_entry_id(l.entry))) {
		lookup_free(&l);
		return -EINVAL;
	}
	size_t n = git_blob_rawsize(blob) < size - 1 ? git_blob_rawsize(blob) : size - 1;
	memcpy(buf, git_blob_rawcontent(blob), n);	/* a Git symlink's blob is its target */
	buf[n] = 0;
	git_blob_free(blob);
	lookup_free(&l);
	return 0;
}

static int gitfs_open(const char *path, struct fuse_file_info *fi)
{
	if ((fi->flags & O_ACCMODE) != O_RDONLY)
		return -EROFS;
	fi->keep_cache = 1;		/* Git objects are immutable: the page cache may keep them */
	return 0;
}

static int gitfs_read(const char *path, char *buf, size_t size, off_t off, struct fuse_file_info *fi)
{
	struct lookup l;
	git_blob *blob;
	int err;

	if (strncmp(path, "/commits/", 9))
		return -ENOENT;
	err = lookup_commit_path(path + 9, &l);
	if (err)
		return err;
	if (!l.entry || git_blob_lookup(&blob, repo, git_tree_entry_id(l.entry))) {
		lookup_free(&l);
		return -EISDIR;
	}
	off_t len = git_blob_rawsize(blob);
	size_t n = off >= len ? 0 : (size_t)(len - off) < size ? (size_t)(len - off) : size;
	memcpy(buf, (const char *)git_blob_rawcontent(blob) + off, n);
	git_blob_free(blob);
	lookup_free(&l);
	return n;
}

static const struct fuse_operations ops = {
	.getattr = gitfs_getattr,
	.readdir = gitfs_readdir,
	.readlink = gitfs_readlink,
	.open = gitfs_open,
	.read = gitfs_read,
};

int main(int argc, char **argv)
{
	if (argc < 3) {
		fprintf(stderr, "usage: %s REPO MOUNTPOINT [fuse options]\n", argv[0]);
		return 1;
	}
	git_libgit2_init();
	repo_path = argv[1];
	if (git_repository_open(&repo, repo_path)) {
		fprintf(stderr, "%s: %s\n", repo_path, git_error_last()->message);
		return 1;
	}
	argv[1] = argv[0];		/* hand FUSE the remaining arguments */
	return fuse_main(argc - 1, argv + 1, &ops, NULL);
}
