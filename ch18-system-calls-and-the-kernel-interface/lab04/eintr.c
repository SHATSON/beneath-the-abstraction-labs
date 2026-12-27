/* eintr.c: what a signal does to a system call that is waiting */
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t hits;
static void on_alarm(int sig) { (void)sig; hits++; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static void handler(int flags)
{
	struct sigaction sa; memset(&sa, 0, sizeof sa);
	sa.sa_handler = on_alarm; sa.sa_flags = flags; sigaction(SIGALRM, &sa, NULL);
}
static void alarm_in(double s)                          /* one SIGALRM after s seconds */
{
	struct itimerval it = { { 0, 0 }, { (long)s, (long)((s - (long)s) * 1e6) } };
	setitimer(ITIMER_REAL, &it, NULL);
}

int main(void)
{
	int p[2]; if (pipe(p)) return 1; char c; double t0; long r;
	const char *mode[] = { "without SA_RESTART", "with SA_RESTART" };
	for (int restart = 0; restart <= 1; restart++) {
		printf("-- handler installed %s\n", mode[restart]);
		handler(restart ? SA_RESTART : 0);

		/* read() on an empty pipe; a writer arrives 0.6 s later from a child */
		if (fork() == 0) { usleep(600000); (void)!write(p[1], "x", 1); _exit(0); }
		alarm_in(0.2); hits = 0; t0 = now();
		r = read(p[0], &c, 1);
		printf("read():      returned %ld (%s) after %.2f s, %d signal(s)\n", r, r < 0 ? strerror(errno) : "ok", now() - t0, hits);
		if (r < 0) { r = read(p[0], &c, 1); printf("             read() again returned %ld after %.2f s\n", r, now() - t0); }

		/* poll() with a 0.6 s timeout */
		alarm_in(0.2); hits = 0; t0 = now();
		r = poll(NULL, 0, 600);
		printf("poll():      returned %ld (%s) after %.2f s\n", r, r < 0 ? strerror(errno) : "timeout", now() - t0);

		/* nanosleep() for 0.6 s: tells you how much was left */
		alarm_in(0.2); t0 = now();
		struct timespec req = { 0, 600000000 }, rem = { 0, 0 };
		r = nanosleep(&req, &rem);
		printf("nanosleep(): returned %ld (%s) after %.2f s, %.2f s remaining\n", r, r < 0 ? strerror(errno) : "ok", now() - t0, rem.tv_nsec / 1e9);
	}
	return 0;
}
