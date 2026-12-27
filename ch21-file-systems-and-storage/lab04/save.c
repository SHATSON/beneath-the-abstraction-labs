/* save.c - four ways to save a file, from wrong to right.
 * usage: save MODE PATH TEXT
 *   plain        open(O_CREAT|O_TRUNC), write, close             (no durability at all)
 *   rename       write PATH.tmp, close, rename over PATH          (atomic, not durable)
 *   fsync        write PATH.tmp, fsync, close, rename             (data durable, name not)
 *   fsync-dir    as fsync, then fsync the containing directory    (correct)                */
#include <fcntl.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void die(const char *what) { perror(what); exit(1); }

static void write_all(int fd, const char *s)
{
	size_t n = strlen(s);
	while (n) {
		ssize_t w = write(fd, s, n);
		if (w < 0) die("write");
		s += w; n -= w;
	}
}

int main(int argc, char **argv)
{
	if (argc != 4) { fprintf(stderr, "usage: save plain|rename|fsync|fsync-dir PATH TEXT\n"); return 2; }
	const char *mode = argv[1], *path = argv[2], *text = argv[3];

	if (!strcmp(mode, "plain")) {
		int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0) die("open");
		write_all(fd, text);
		if (close(fd)) die("close");
		return 0;
	}

	char tmp[4096];
	snprintf(tmp, sizeof tmp, "%s.tmp", path);
	int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd < 0) die("open tmp");
	write_all(fd, text);
	if (strcmp(mode, "rename") && fsync(fd)) die("fsync");	/* the data, and the tmp inode */
	if (close(fd)) die("close");				/* close() does not imply fsync */
	if (rename(tmp, path)) die("rename");			/* atomic: old or new, never half */

	if (!strcmp(mode, "fsync-dir")) {
		char dirbuf[4096];
		snprintf(dirbuf, sizeof dirbuf, "%s", path);
		int dfd = open(dirname(dirbuf), O_RDONLY | O_DIRECTORY);
		if (dfd < 0) die("open dir");
		if (fsync(dfd)) die("fsync dir");		/* makes the rename itself durable */
		close(dfd);
	}
	return 0;
}
