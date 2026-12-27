#define _GNU_SOURCE
/* jsh.c - a minimal job-control shell: pipelines, process groups, the terminal's
 * foreground group, Ctrl-C and Ctrl-Z, "jobs", "fg %n", "bg %n", trailing "&". */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#define MAXJOBS 16
#define MAXPROCS 8
#define MAXARGS 16

struct job {
	pid_t pgid;			/* 0 = free slot */
	pid_t pids[MAXPROCS];
	int nprocs, alive, stopped;	/* processes not yet exited; how many are stopped */
	char cmd[128];
	struct termios tmodes;		/* terminal modes saved when it stopped */
	int saved;			/* ... if it stopped in the foreground */
	int intr;			/* a process died of SIGINT */
};
static struct job jobs[MAXJOBS];
static int tty = STDIN_FILENO;
static pid_t shell_pgid;
static struct termios shell_tmodes;

static struct job *find_pid(pid_t pid)
{
	for (int j = 0; j < MAXJOBS; j++)
		for (int i = 0; i < jobs[j].nprocs; i++)
			if (jobs[j].pgid && jobs[j].pids[i] == pid)
				return &jobs[j];
	return NULL;
}

/* record one status change reported by waitpid */
static void note(pid_t pid, int status)
{
	struct job *j = find_pid(pid);
	if (!j) return;
	if (WIFSTOPPED(status)) j->stopped++;
	else {					/* exited or killed */
		j->alive--;
		if (WIFSIGNALED(status) && WTERMSIG(status) == SIGINT)
			j->intr = 1;
		else if (WIFSIGNALED(status))
			printf("[%ld] %d terminated by %s\n", j - jobs + 1, pid, strsignal(WTERMSIG(status)));
	}
}

static void report_done(void)			/* free slots of finished jobs */
{
	for (int j = 0; j < MAXJOBS; j++)
		if (jobs[j].pgid && jobs[j].alive == 0) {
			printf("[%d] Done\t%s\n", j + 1, jobs[j].cmd);
			jobs[j].pgid = 0;
		}
}

/* hand the terminal to job j and wait until it stops or finishes */
static void wait_fg(struct job *j)
{
	tcsetpgrp(tty, j->pgid);
	while (j->alive > 0 && j->stopped < j->alive) {
		int status;
		pid_t pid = waitpid(-j->pgid, &status, WUNTRACED);
		if (pid < 0) { if (errno == EINTR) continue; break; }
		note(pid, status);
	}
	tcsetpgrp(tty, shell_pgid);		/* take the terminal back */
	if (j->intr) printf("\n");		/* the ^C echo left the cursor mid-line */
	if (j->alive > 0) {			/* stopped: remember its terminal modes */
		tcgetattr(tty, &j->tmodes);
		j->saved = 1;
		printf("\n[%ld] Stopped\t%s\n", j - jobs + 1, j->cmd);
	} else {
		j->pgid = 0;
	}
	tcsetattr(tty, TCSADRAIN, &shell_tmodes);
}

static void launch(char *line, int bg)
{
	struct job *j = NULL;
	for (int k = 0; k < MAXJOBS && !j; k++)
		if (!jobs[k].pgid) j = &jobs[k];
	if (!j) { printf("too many jobs\n"); return; }
	memset(j, 0, sizeof *j);
	snprintf(j->cmd, sizeof j->cmd, "%s%s", line, bg ? " &" : "");

	char *stages[MAXPROCS];
	int n = 0;
	for (char *s = strtok(line, "|"); s && n < MAXPROCS; s = strtok(NULL, "|"))
		stages[n++] = s;
	int in = -1;
	for (int i = 0; i < n; i++) {
		int p[2] = { -1, -1 };
		if (i < n - 1 && pipe2(p, O_CLOEXEC)) { perror("pipe"); return; }
		pid_t pid = fork();
		if (pid == 0) {
			pid_t pg = j->pgid ? j->pgid : getpid();
			setpgid(0, pg);			/* join the job's group (race: see text) */
			if (!bg) tcsetpgrp(tty, pg);
			signal(SIGINT, SIG_DFL); signal(SIGQUIT, SIG_DFL);
			signal(SIGTSTP, SIG_DFL); signal(SIGTTIN, SIG_DFL); signal(SIGTTOU, SIG_DFL);
			if (in != -1) dup2(in, 0);
			if (p[1] != -1) dup2(p[1], 1);
			char *argv[MAXARGS];
			int a = 0;
			for (char *t = strtok(stages[i], " \t"); t && a < MAXARGS - 1; t = strtok(NULL, " \t"))
				argv[a++] = t;
			argv[a] = NULL;
			if (!a) _exit(0);
			execvp(argv[0], argv);
			fprintf(stderr, "jsh: %s: %s\n", argv[0], strerror(errno));
			_exit(127);
		}
		if (!j->pgid) j->pgid = pid;
		setpgid(pid, j->pgid);			/* the parent does it too, for the same race */
		j->pids[j->nprocs++] = pid;
		j->alive++;
		if (in != -1) close(in);
		if (p[1] != -1) close(p[1]);
		in = p[0];
	}
	if (bg) printf("[%ld] %d\n", j - jobs + 1, j->pgid);
	else wait_fg(j);
}

static struct job *job_arg(char *arg)
{
	int n = arg && arg[0] == '%' ? atoi(arg + 1) : 0;
	if (n < 1 || n > MAXJOBS || !jobs[n - 1].pgid) { printf("jsh: no such job\n"); return NULL; }
	return &jobs[n - 1];
}

int main(void)
{
	/* a job-control shell must be in the foreground of its terminal, in its own group */
	while (tcgetpgrp(tty) != (shell_pgid = getpgrp()))
		kill(-shell_pgid, SIGTTIN);
	signal(SIGINT, SIG_IGN); signal(SIGQUIT, SIG_IGN); signal(SIGTSTP, SIG_IGN);
	signal(SIGTTIN, SIG_IGN); signal(SIGTTOU, SIG_IGN);
	setpgid(0, 0);
	shell_pgid = getpgrp();
	tcsetpgrp(tty, shell_pgid);
	tcgetattr(tty, &shell_tmodes);

	char line[256];
	for (;;) {
		int status;
		pid_t pid;
		while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED)) > 0)
			note(pid, status);		/* background jobs: reap without blocking */
		report_done();
		printf("jsh$ ");
		fflush(stdout);
		if (!fgets(line, sizeof line, stdin)) break;
		line[strcspn(line, "\n")] = 0;
		char *cmd = line + strspn(line, " \t");
		if (!*cmd) continue;
		int bg = 0;
		char *amp = strrchr(cmd, '&');
		if (amp && amp[1 + strspn(amp + 1, " \t")] == 0) { *amp = 0; bg = 1; }
		for (char *e = cmd + strlen(cmd); e > cmd && (e[-1] == ' ' || e[-1] == '\t'); ) *--e = 0;

		char copy[256];
		snprintf(copy, sizeof copy, "%s", cmd);
		char *word = strtok(copy, " \t"), *arg = strtok(NULL, " \t");
		if (!strcmp(word, "exit")) break;
		if (!strcmp(word, "jobs")) {
			for (int j = 0; j < MAXJOBS; j++)
				if (jobs[j].pgid)
					printf("[%d] %-8s pgid %d  %s\n", j + 1,
					       jobs[j].stopped >= jobs[j].alive ? "Stopped" : "Running",
					       jobs[j].pgid, jobs[j].cmd);
			continue;
		}
		if (!strcmp(word, "fg") || !strcmp(word, "bg")) {
			struct job *j = job_arg(arg);
			if (!j) continue;
			if (word[0] == 'f') {
				if (j->saved) tcsetattr(tty, TCSADRAIN, &j->tmodes);
				kill(-j->pgid, SIGCONT);
				j->stopped = 0;
				wait_fg(j);
			} else {
				kill(-j->pgid, SIGCONT);
				j->stopped = 0;		/* we sent SIGCONT; no need to wait to be told */
				printf("[%ld] %s\n", j - jobs + 1, j->cmd);
			}
			continue;
		}
		launch(cmd, bg);
	}
	return 0;
}
