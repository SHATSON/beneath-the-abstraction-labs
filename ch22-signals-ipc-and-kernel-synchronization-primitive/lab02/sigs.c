#define _GNU_SOURCE
/* sigs.c - five experiments with sigaction, signal masks and sigwaitinfo */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t count;
static void counter(int sig) { (void)sig; count++; }
static void nothing(int sig) { (void)sig; }
static sigset_t inside;			/* the mask as seen from inside a handler */
static void record(int sig) { (void)sig; sigprocmask(SIG_SETMASK, NULL, &inside); }

static void install(int sig, void (*fn)(int), int flags)
{
	struct sigaction sa = { .sa_handler = fn, .sa_flags = flags };
	sigemptyset(&sa.sa_mask);
	sigaction(sig, &sa, NULL);
}

static void status_line(const char *field)	/* print a line of /proc/self/status */
{
	char line[256];
	FILE *f = fopen("/proc/self/status", "r");
	while (fgets(line, sizeof line, f))
		if (!strncmp(line, field, strlen(field)))
			printf("    %s", line);
	fclose(f);
}

int main(int argc, char **argv)
{
	if (argc > 1 && !strcmp(argv[1], "child")) {	/* experiment 5, after exec */
		printf("  after exec:\n");
		status_line("SigBlk");
		status_line("SigIgn");
		status_line("SigCgt");
		return 0;
	}
	sigset_t set, old;

	/* 1. standard signals coalesce while blocked; real-time signals queue, in order */
	printf("1. five SIGUSR1 and five SIGRTMIN sent while blocked\n");
	install(SIGUSR1, counter, 0);
	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	sigprocmask(SIG_BLOCK, &set, &old);
	for (int i = 0; i < 5; i++)
		kill(getpid(), SIGUSR1);
	sigpending(&set);
	printf("   pending: SIGUSR1 %s\n", sigismember(&set, SIGUSR1) ? "yes" : "no");
	sigprocmask(SIG_SETMASK, &old, NULL);		/* delivered here */
	printf("   SIGUSR1 handler ran %d time(s)\n", (int)count);

	sigemptyset(&set);
	sigaddset(&set, SIGRTMIN);
	sigprocmask(SIG_BLOCK, &set, NULL);
	for (int i = 1; i <= 5; i++)
		sigqueue(getpid(), SIGRTMIN, (union sigval){ .sival_int = i * 100 });

	/* 2. sigwaitinfo: take blocked signals synchronously, with who sent them and their data */
	printf("2. sigwaitinfo on the queued SIGRTMIN, then a SIGUSR2 from a child\n");
	siginfo_t si;
	for (int i = 0; i < 5; i++) {
		sigwaitinfo(&set, &si);
		printf("   SIGRTMIN: si_code %s, value %d, from pid %d\n",
		       si.si_code == SI_QUEUE ? "SI_QUEUE" : "other", si.si_value.sival_int, si.si_pid);
	}
	sigaddset(&set, SIGUSR2);
	sigprocmask(SIG_BLOCK, &set, NULL);
	pid_t child = fork();
	if (child == 0) {
		kill(getppid(), SIGUSR2);
		_exit(0);
	}
	sigwaitinfo(&set, &si);
	printf("   %s from pid %d (the child is %d), uid %d, si_code %s\n", strsignal(si.si_signo),
	       si.si_pid, child, si.si_uid, si.si_code == SI_USER ? "SI_USER" : "other");
	waitpid(child, NULL, 0);

	/* 3. a blocking read interrupted by a signal: restarted, or EINTR */
	printf("3. read() on an empty pipe, interrupted by SIGALRM after 1 s\n");
	int p[2];
	char c;
	if (pipe(p)) return 1;
	for (int restart = 1; restart >= 0; restart--) {
		install(SIGALRM, nothing, restart ? SA_RESTART : 0);
		alarm(1);
		if (restart) {				/* so this read can finish: a writer 2 s later */
			if (fork() == 0) { sleep(2); if (write(p[1], "!", 1)) {} _exit(0); }
		}
		ssize_t n = read(p[0], &c, 1);
		printf("   %-10s read returned %zd%s%s\n", restart ? "SA_RESTART:" : "no flag:", n,
		       n < 0 ? ", errno " : "", n < 0 ? strerrorname_np(errno) : " (restarted after the handler)");
		wait(NULL);
	}

	/* 4. a handler runs with its own signal blocked (and sa_mask added); SA_NODEFER undoes that */
	printf("4. the mask inside a handler\n");
	sigprocmask(SIG_SETMASK, &old, NULL);
	struct sigaction sa = { .sa_handler = nothing };
	sigemptyset(&sa.sa_mask);
	sigaddset(&sa.sa_mask, SIGTERM);
	sigprocmask(SIG_SETMASK, NULL, &set);
	printf("   outside: SIGUSR1 blocked %d, SIGTERM blocked %d\n", sigismember(&set, SIGUSR1), sigismember(&set, SIGTERM));
	sa.sa_handler = record;			/* the same sa_mask, now recording the mask */
	sigaction(SIGUSR1, &sa, NULL);
	raise(SIGUSR1);
	printf("   inside the handler: SIGUSR1 blocked %d, SIGTERM blocked %d\n",
	       sigismember(&inside, SIGUSR1), sigismember(&inside, SIGTERM));

	/* 5. what survives exec: the mask and ignored signals do, handlers cannot */
	printf("5. across exec, with SIGINT ignored, SIGUSR1 caught and SIGHUP blocked\n");
	signal(SIGINT, SIG_IGN);
	install(SIGUSR1, counter, 0);
	sigemptyset(&set);
	sigaddset(&set, SIGHUP);
	sigprocmask(SIG_SETMASK, &set, NULL);
	printf("  before exec:\n");
	status_line("SigBlk");
	status_line("SigIgn");
	status_line("SigCgt");
	fflush(stdout);
	execl("/proc/self/exe", argv[0], "child", (char *)NULL);
	perror("exec");
	return 1;
}
