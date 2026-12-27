#define _GNU_SOURCE
/* pipeline.c - run "cmd1 | cmd2 | ... | cmdN" the way a shell does.
 * Usage: ./pipeline [-leak] 'cmd args' 'cmd args' ...
 * With -leak, the parent forgets to close its copies of the pipe ends. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAXARGS 32

static void split(char *s, char **argv)		/* split on spaces, no quoting */
{
	int n = 0;
	for (char *t = strtok(s, " "); t && n < MAXARGS - 1; t = strtok(NULL, " "))
		argv[n++] = t;
	argv[n] = NULL;
}

int main(int argc, char **argv)
{
	int leak = argc > 1 && !strcmp(argv[1], "-leak");
	char **cmds = argv + 1 + leak;
	int n = argc - 1 - leak;
	if (n < 1) {
		fprintf(stderr, "usage: %s [-leak] 'cmd' 'cmd' ...\n", argv[0]);
		return 2;
	}
	pid_t pids[n];
	int in = -1;				/* read end feeding the next command */

	for (int i = 0; i < n; i++) {
		int p[2] = { -1, -1 };
		if (i < n - 1 && pipe(p) < 0) {
			perror("pipe");
			return 1;
		}
		pids[i] = fork();
		if (pids[i] == 0) {
			if (in != -1) {			/* stdin from the previous pipe */
				dup2(in, STDIN_FILENO);
				close(in);
			}
			if (p[1] != -1) {		/* stdout into the next pipe */
				dup2(p[1], STDOUT_FILENO);
				close(p[1]);
				close(p[0]);		/* this child never reads its own pipe */
			}
			char *args[MAXARGS];
			split(cmds[i], args);
			execvp(args[0], args);
			fprintf(stderr, "%s: %m\n", args[0]);
			_exit(127);
		}
		if (!leak) {				/* the parent keeps nothing it does not need */
			if (in != -1) close(in);
			if (p[1] != -1) close(p[1]);
		}
		in = p[0];
	}
	if (!leak && in != -1) close(in);

	int status = 0;
	for (int i = 0; i < n; i++) {
		waitpid(pids[i], &status, 0);
		fprintf(stderr, "[%d] %s: exit %d\n", pids[i], cmds[i],
			WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	}
	return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}
