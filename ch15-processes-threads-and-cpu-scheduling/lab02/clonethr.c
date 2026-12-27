/* clonethr.c - a thread made with clone() by hand, next to a pthread and a forked process */
#define _GNU_SOURCE
#include <linux/futex.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int shared = 0;                         /* one variable, three kinds of child */
static volatile pid_t child_tid = 1;           /* the kernel clears this when the clone thread exits */

static int clone_fn(void *arg)
{
    shared += 1;
    printf("  clone thread: pid %d tid %d, shared = %d, arg = %s\n", getpid(), gettid(), shared, (char *)arg);
    return 0;
}

static void *pthread_fn(void *arg)
{
    shared += 10;
    printf("  pthread:      pid %d tid %d, shared = %d, arg = %s\n", getpid(), gettid(), shared, (char *)arg);
    return NULL;
}

static int nothing(void *arg) { (void)arg; return 0; }      /* returning ends just this thread */
static void *pnothing(void *arg) { return arg; }

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main(void)
{
    printf("main:           pid %d tid %d, shared = %d\n", getpid(), gettid(), shared);

    /* 1. clone() with the flags that make a thread: share memory, files, signal handlers, thread group */
    size_t stack_size = 64 * 1024;
    char *stack = malloc(stack_size);
    int flags = CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_THREAD | CLONE_SYSVSEM
              | CLONE_PARENT_SETTID | CLONE_CHILD_CLEARTID;
    pid_t tid = clone(clone_fn, stack + stack_size, flags, "hand-made", &child_tid, NULL, &child_tid);
    /* A CLONE_THREAD child can't be waited for: wait on the futex the kernel clears and wakes. */
    while (child_tid) syscall(SYS_futex, &child_tid, FUTEX_WAIT, tid, NULL, NULL, 0);
    printf("main: clone thread %d finished, shared = %d\n", tid, shared);

    /* 2. a pthread */
    pthread_t t;
    pthread_create(&t, NULL, pthread_fn, "pthread");
    pthread_join(t, NULL);
    printf("main: pthread joined, shared = %d\n", shared);

    /* 3. fork(): a copy, not a sharer */
    fflush(stdout);                            /* don't let the child inherit unwritten output */
    pid_t pid = fork();
    if (pid == 0) { shared += 100; printf("  fork child:   pid %d tid %d, shared = %d\n", getpid(), gettid(), shared); fflush(stdout); _exit(0); }
    waitpid(pid, NULL, 0);
    printf("main: fork child reaped, shared = %d\n", shared);

    /* 4. what does each cost? create and finish 10,000 of each */
    enum { N = 10000 };
    double t0 = now();
    for (int i = 0; i < N; i++) {
        child_tid = 1;
        pid_t c = clone(nothing, stack + stack_size, flags, NULL, &child_tid, NULL, &child_tid);
        while (child_tid) syscall(SYS_futex, &child_tid, FUTEX_WAIT, c, NULL, NULL, 0);
    }
    double t1 = now();
    for (int i = 0; i < N; i++) { pthread_create(&t, NULL, pnothing, NULL); pthread_join(t, NULL); }
    double t2 = now();
    for (int i = 0; i < N; i++) { pid_t c = fork(); if (c == 0) _exit(0); waitpid(c, NULL, 0); }
    double t3 = now();
    printf("create + finish, average of %d: clone thread %.1f us, pthread %.1f us, fork %.1f us\n",
           N, (t1 - t0) / N * 1e6, (t2 - t1) / N * 1e6, (t3 - t2) / N * 1e6);
    return 0;
}
