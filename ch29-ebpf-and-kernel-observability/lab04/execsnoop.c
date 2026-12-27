/* execsnoop.c - user half: open, load and attach the BPF object through its generated skeleton,
 * then print events from the ring buffer for SECS seconds.
 * Build: see the Makefile.   Usage: ./execsnoop [SECS] */
#include <bpf/libbpf.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "execsnoop.h"
#include "execsnoop.skel.h"

static int on_event(void *ctx, void *data, size_t len) {
    const struct event *e = data;
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    printf("%02ld:%02ld:%02ld %-7d %-7d %-5u %-12s %s\n", (t.tv_sec / 3600) % 24, (t.tv_sec / 60) % 60,
           t.tv_sec % 60, e->pid, e->ppid, e->uid, e->comm, e->filename);
    return 0;
}

int main(int argc, char **argv) {
    int secs = argc > 1 ? atoi(argv[1]) : 10;
    struct execsnoop_bpf *skel = execsnoop_bpf__open_and_load();     /* parse, relocate, verify */
    if (!skel) { fprintf(stderr, "failed to open and load the BPF object\n"); return 1; }
    if (execsnoop_bpf__attach(skel)) { fprintf(stderr, "failed to attach\n"); return 1; }
    struct ring_buffer *rb = ring_buffer__new(bpf_map__fd(skel->maps.events), on_event, NULL, NULL);
    printf("%-8s %-7s %-7s %-5s %-12s %s\n", "TIME", "PID", "PPID", "UID", "COMM", "FILENAME");
    fflush(stdout);
    time_t end = time(NULL) + secs;
    while (time(NULL) < end)
        if (ring_buffer__poll(rb, 100) < 0) break;                     /* wait up to 100 ms */
    ring_buffer__free(rb);
    execsnoop_bpf__destroy(skel);
    return 0;
}
