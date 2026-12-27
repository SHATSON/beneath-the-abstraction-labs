/* test_upper.c - run copy_upper once normally, then once per resource acquisition with
 * that acquisition forced to fail, checking for leaked file descriptors after each run.
 * (LeakSanitizer can't see a leaked FILE: the C library keeps every open FILE on a list,
 * so it is still "reachable". Counting open descriptors in /proc/self/fd does see it.) */
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include "upper.h"

extern int fail_at, calls;

static int open_fds(void)
{
    int n = 0;
    DIR *d = opendir("/proc/self/fd");
    while (readdir(d)) n++;
    closedir(d);
    return n;
}

int main(void)
{
    FILE *f = fopen("in.txt", "w");
    fputs("hello, error paths\n", f);
    fclose(f);

    int before = open_fds(), leaks = 0;
    calls = 0; fail_at = -1;
    int rc = copy_upper("in.txt", "out.txt");
    int total = calls;
    printf("normal run: rc=%d, %d wrapped calls, fd change %+d\n", rc, total, open_fds() - before);
    for (int k = 0; k < total; k++) {
        before = open_fds();
        calls = 0; fail_at = k;
        rc = copy_upper("in.txt", "out.txt");
        int delta = open_fds() - before;
        leaks += delta;
        printf("call %d forced to fail: rc=%d, fd change %+d%s\n", k, rc, delta, delta ? "  <-- LEAK" : "");
    }
    printf("%s\n", leaks ? "FAIL: descriptors leaked on error paths" : "PASS: no leaks on any path");
    return leaks != 0;
}
