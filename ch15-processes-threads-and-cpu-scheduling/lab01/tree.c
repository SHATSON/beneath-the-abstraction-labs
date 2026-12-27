/* tree.c - build a small process tree with fork, exec and wait */
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    printf("parent %d\n", getpid());
    fflush(stdout);                      /* or the child inherits the unflushed buffer */
    for (int i = 0; i < 2; i++) {
        pid_t pid = fork();
        if (pid == 0) {                  /* child */
            if (i == 0) {                /* the first child forks a grandchild, then execs */
                if (fork() == 0) { execlp("sleep", "sleep", "0.2", (char *)NULL); _exit(127); }
                wait(NULL);
                execlp("echo", "echo", "child 0 became echo", (char *)NULL);
            } else {
                execlp("sh", "sh", "-c", "exit 7", (char *)NULL);
            }
            _exit(127);                  /* only reached if exec failed */
        }
    }
    int status;
    pid_t pid;
    while ((pid = wait(&status)) > 0)
        printf("parent: child %d exited with status %d\n", pid, WEXITSTATUS(status));
    return 0;
}
