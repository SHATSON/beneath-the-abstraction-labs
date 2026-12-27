/* app.c - three kinds of request: compute, sleep, and write+fsync. Each is wrapped in the
   LTTng-UST tracepoints from Lab 2; the kernel side is recorded separately with perf. */
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "app_tp.h"

static char buf[64 * 1024];
static long handle(int id, const char *route, int fd) {
    if (strcmp(route, "/sleep") == 0) { struct timespec ts = {0, 2000000}; nanosleep(&ts, 0); return 0; }
    if (strcmp(route, "/save") == 0) { if (write(fd, buf, sizeof buf) < 0) return -1; fsync(fd); return sizeof buf; }
    long h = 0; for (long i = 0; i < 300000; i++) h = h * 31 + (i ^ id);       /* compute */
    return h & 1;
}

int main(void) {
    const char *routes[] = { "/compute", "/sleep", "/save" };
    int fd = open("data.bin", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    memset(buf, 'x', sizeof buf);
    usleep(100000);                                  /* let both recorders settle */
    for (int id = 0; id < 6; id++) {
        const char *route = routes[id % 3];
        lttng_ust_tracepoint(app, request_start, id, route);
        long bytes = handle(id, route, fd);
        lttng_ust_tracepoint(app, request_end, id, 200, bytes);
    }
    close(fd);
    return 0;
}
