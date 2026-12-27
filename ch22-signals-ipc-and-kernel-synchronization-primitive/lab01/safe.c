#define _GNU_SOURCE
/* safe.c - the same workload with a correct handler: it only touches a sig_atomic_t and
 * calls write(2), which is async-signal-safe, preserving errno. The main loop does the work.
 * usage: safe [seconds] [threads] */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t pending;	/* the only shared state the handler touches */
static int selfpipe[2];			/* for loops that sleep in poll()/read(): wake them */

static void handler(int sig)
{
	int saved = errno;		/* write() may change errno; the interrupted code may be using it */
	(void)sig;
	pending++;
	if (write(selfpipe[1], "x", 1) < 0) {}	/* nonblocking: a full pipe already holds a wakeup */
	errno = saved;
}

static void *idle(void *arg) { (void)arg; pause(); return NULL; }

int main(int argc, char **argv)
{
	int seconds = argc > 1 ? atoi(argv[1]) : 5;
	if (argc > 2) {
		pthread_t t;
		sigset_t all, old;
		sigfillset(&all);
		pthread_sigmask(SIG_BLOCK, &all, &old);
		pthread_create(&t, NULL, idle, NULL);
		pthread_sigmask(SIG_SETMASK, &old, NULL);
	}
	if (pipe2(selfpipe, O_NONBLOCK | O_CLOEXEC)) { perror("pipe2"); return 1; }
	struct sigaction sa = { .sa_handler = handler, .sa_flags = SA_RESTART };
	sigemptyset(&sa.sa_mask);
	sigaction(SIGALRM, &sa, NULL);
	struct itimerval it = { { 0, 50 }, { 0, 50 } };
	setitimer(ITIMER_REAL, &it, NULL);

	time_t end = time(NULL) + seconds;
	unsigned long loops = 0, ticks = 0;
	char drain[256];
	while (time(NULL) < end) {
		void *v[16];
		for (int i = 0; i < 16; i++) v[i] = malloc(2048 + i * 512);
		for (int i = 0; i < 16; i++) free(v[i]);
		loops++;
		if (pending) {			/* do the real work here, in normal context */
			ticks += pending;	/* (a racy read-and-clear is fine for a statistic) */
			pending = 0;
			while (read(selfpipe[0], drain, sizeof drain) > 0)
				;
			char *p = malloc(4096);	/* now perfectly safe */
			snprintf(p, 4096, "tick");
			free(p);
		}
	}
	printf("finished: %lu loops, %lu signals handled\n", loops, ticks);
	return 0;
}
