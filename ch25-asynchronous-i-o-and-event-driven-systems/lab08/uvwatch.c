/* uvwatch.c - watch a directory with libuv and print each change, with a stat() of the file
 * done on libuv's thread pool so the loop never blocks on the file system.
 * Usage: ./uvwatch DIR */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uv.h>

static const char *dir;

struct statreq { uv_fs_t req; char path[512]; };

static void on_stat(uv_fs_t *req)		/* runs on the loop thread when the pool is done */
{
	struct statreq *s = (struct statreq *)req;
	if (req->result < 0) printf("  %s: gone (%s)\n", s->path, uv_strerror(req->result));
	else printf("  %s: %lld bytes\n", s->path, (long long)req->statbuf.st_size);
	fflush(stdout);
	uv_fs_req_cleanup(req);
	free(s);
}

static void on_change(uv_fs_event_t *h, const char *name, int events, int status)
{
	(void)h;
	if (status < 0) { fprintf(stderr, "watch: %s\n", uv_strerror(status)); return; }
	printf("%s%s %s\n", events & UV_RENAME ? "rename" : "", events & UV_CHANGE ? "change" : "", name ? name : "?");
	if (!name) return;
	struct statreq *s = malloc(sizeof *s);
	snprintf(s->path, sizeof s->path, "%s/%s", dir, name);
	uv_fs_stat(uv_default_loop(), &s->req, s->path, on_stat);	/* async: queued to the pool */
}

int main(int argc, char **argv)
{
	dir = argc > 1 ? argv[1] : ".";
	uv_fs_event_t ev;
	uv_fs_event_init(uv_default_loop(), &ev);
	int r = uv_fs_event_start(&ev, on_change, dir, 0);
	if (r < 0) { fprintf(stderr, "uv_fs_event_start: %s\n", uv_strerror(r)); return 1; }
	printf("watching %s\n", dir);
	fflush(stdout);
	return uv_run(uv_default_loop(), UV_RUN_DEFAULT);
}
