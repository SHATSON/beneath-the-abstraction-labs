/* scx_lab.c: load scx_lab, run a command under it, report, unload.
 * usage: scx_lab SLICE_US COMMAND [ARGS...]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <bpf/bpf.h>
#include <scx/common.h>
#include "scx_lab.bpf.skel.h"

struct usage { u64 runs, ns; char comm[16]; };   /* must match scx_lab.bpf.c */

struct row { u32 tgid; struct usage u; };

static int by_ns(const void *a, const void *b)   /* biggest CPU user first */
{
	const struct row *x = a, *y = b;
	return (y->u.ns > x->u.ns) - (y->u.ns < x->u.ns);
}

static void show_state(const char *when)
{
	char buf[64] = "?";
	FILE *f = fopen("/sys/kernel/sched_ext/state", "r");
	if (f) { if (fscanf(f, "%63s", buf) != 1) buf[0] = 0; fclose(f); }
	printf("sched_ext %s: %s\n", when, buf);
}

int main(int argc, char **argv)
{
	if (argc < 3) { fprintf(stderr, "usage: %s SLICE_US CMD...\n", argv[0]); return 2; }
	struct scx_lab *skel = SCX_OPS_OPEN(lab_ops, scx_lab);
	skel->rodata->slice_ns = strtoull(argv[1], NULL, 0) * 1000;
	skel->rodata->stall = getenv("STALL") != NULL;
	SCX_OPS_LOAD(skel, lab_ops, scx_lab, uei);
	struct bpf_link *link = SCX_OPS_ATTACH(skel, lab_ops, scx_lab);
	show_state("after attach");

	pid_t pid = fork();
	if (pid == 0) { execvp(argv[2], argv + 2); _exit(127); }
	int status; waitpid(pid, &status, 0);

	/* Who used the CPUs while the command ran? Print the top five. */
	static struct row rows[4096];
	int fd = bpf_map__fd(skel->maps.usage), nrows = 0;
	u32 key, *prev = NULL;
	while (nrows < 4096 && bpf_map_get_next_key(fd, prev, &key) == 0) {
		rows[nrows].tgid = key;
		bpf_map_lookup_elem(fd, &key, &rows[nrows].u);
		nrows++; prev = &rows[nrows - 1].tgid;
	}
	qsort(rows, nrows, sizeof(rows[0]), by_ns);
	printf("%d thread groups ran under scx_lab; top CPU users:\n", nrows);
	for (int i = 0; i < nrows && i < 5; i++)
		printf("  %-16s tgid %-6u %6llu runs %8.1f ms\n", rows[i].u.comm, rows[i].tgid,
		       (unsigned long long)rows[i].u.runs, rows[i].u.ns / 1e6);

	bpf_link__destroy(link);
	UEI_REPORT(skel, uei);
	show_state("after detach");
	scx_lab__destroy(skel);
	return 0;
}
