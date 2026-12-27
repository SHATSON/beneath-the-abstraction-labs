/* miniinit.c - a minimal init for containers: start one child, forward termination signals
 * to it, and reap every process that gets re-parented to us, until the child exits.
 * Build: gcc -O2 -Wall -static -o miniinit miniinit.c     Usage: miniinit CMD [ARGS...] */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile pid_t child;

static void forward(int sig) { if (child > 0) kill(child, sig); }

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: miniinit CMD...\n"); return 2; }
    struct sigaction sa = {.sa_handler = forward};
    sigemptyset(&sa.sa_mask);
    int sigs[] = {SIGTERM, SIGINT, SIGHUP, SIGQUIT, SIGUSR1, SIGUSR2};
    for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++) sigaction(sigs[i], &sa, NULL);
    child = fork();
    if (child == 0) { execvp(argv[1], argv + 1); perror("exec"); _exit(127); }
    int status, code = 0, reaped = 0;
    for (;;) {                                  /* reap anything: the child and orphans alike */
        pid_t p = wait(&status);
        if (p < 0) { if (errno == EINTR) continue; break; }
        reaped++;
        if (p == child) {
            code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
            break;
        }
    }
    fprintf(stderr, "miniinit: child exited with %d, %d process(es) reaped\n", code, reaped);
    return code;
}
