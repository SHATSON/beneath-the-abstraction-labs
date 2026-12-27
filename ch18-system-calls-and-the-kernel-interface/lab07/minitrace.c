/* minitrace.c: a small strace. usage: minitrace [-q] [-deny NAME] PROGRAM [ARGS...]
 *   prints every system call with its first three arguments and its result;
 *   -q counts instead of printing; -deny NAME makes every call NAME fail with EPERM */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>
#include "names.h"
#define NNAMES (sizeof sysname / sizeof sysname[0])

static const char *name(long nr) { static char b[32]; if (nr >= 0 && nr < (long)NNAMES && sysname[nr]) return sysname[nr]; snprintf(b, sizeof b, "syscall_%ld", nr); return b; }

int main(int argc, char **argv)
{
	int quiet = 0; long deny = -1; int a = 1;
	for (; a < argc && argv[a][0] == '-'; a++) {
		if (!strcmp(argv[a], "-q")) quiet = 1;
		else if (!strcmp(argv[a], "-deny")) { for (long i = 0; i < (long)NNAMES; i++) if (sysname[i] && !strcmp(sysname[i], argv[a + 1])) deny = i; a++; }
	}
	pid_t child = fork();
	if (child == 0) {
		ptrace(PTRACE_TRACEME, 0, 0, 0);        /* let my parent trace me */
		raise(SIGSTOP);                          /* wait until it is ready */
		execvp(argv[a], argv + a);
		_exit(127);
	}
	int status; waitpid(child, &status, 0);
	/* TRACESYSGOOD: syscall stops show up as SIGTRAP|0x80, so they can't be confused with a real SIGTRAP */
	ptrace(PTRACE_SETOPTIONS, child, 0, PTRACE_O_TRACESYSGOOD | PTRACE_O_EXITKILL);
	long count = 0, stops = 0; int in_call = 0, denied = 0;
	for (;;) {
		ptrace(PTRACE_SYSCALL, child, 0, 0);    /* run until the next syscall entry or exit */
		waitpid(child, &status, 0);
		if (WIFEXITED(status)) break;
		if (!(WIFSTOPPED(status) && WSTOPSIG(status) == (SIGTRAP | 0x80))) continue;   /* (signals not forwarded) */
		stops++;
		struct user_regs_struct r; ptrace(PTRACE_GETREGS, child, 0, &r);
		if (!in_call) {                          /* entry: number in orig_rax, arguments in rdi, rsi, rdx */
			count++;
			if (!quiet) fprintf(stderr, "%s(%#llx, %#llx, %#llx)", name(r.orig_rax), r.rdi, r.rsi, r.rdx);
			if ((long)r.orig_rax == deny) {      /* replace the call with an invalid one: the kernel skips it */
				r.orig_rax = -1; ptrace(PTRACE_SETREGS, child, 0, &r); denied = 1;
			}
		} else {                                 /* exit: result in rax */
			if (denied) { r.rax = -EPERM; ptrace(PTRACE_SETREGS, child, 0, &r); denied = 0; }
			if (!quiet) {
				if ((long)r.rax < 0 && (long)r.rax > -4096) fprintf(stderr, " = -1 %s\n", strerrorname_np(-(long)r.rax));
				else fprintf(stderr, " = %#llx\n", r.rax);
			}
		}
		in_call = !in_call;
	}
	fprintf(stderr, "+++ exited with %d: %ld system calls, %ld ptrace stops +++\n", WEXITSTATUS(status), count, stops);
	return 0;
}
