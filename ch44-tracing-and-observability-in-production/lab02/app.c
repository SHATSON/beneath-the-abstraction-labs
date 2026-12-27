/* app.c - a toy request handler instrumented with two LTTng-UST tracepoints. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "app_tp.h"

static long handle(int id, const char *route) {          /* pretend work: hash some bytes */
    long n = strcmp(route, "/big") == 0 ? 200000 : 2000, h = 0;
    for (long i = 0; i < n; i++) h = h * 31 + (i ^ id);
    return n + (h & 1);
}

int main(int argc, char **argv) {
    int requests = argc > 1 ? atoi(argv[1]) : 6;
    const char *routes[] = { "/", "/user", "/big" };
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int id = 0; id < requests; id++) {
        const char *route = routes[id % 3];
        lttng_ust_tracepoint(app, request_start, id, route);
        long bytes = handle(id, route);
        lttng_ust_tracepoint(app, request_end, id, id % 5 == 4 ? 500 : 200, bytes);
    }
    clock_gettime(CLOCK_MONOTONIC, &b);
    fprintf(stderr, "%d requests in %.3f ms\n", requests,
            (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6);
    return 0;
}
