/* unsafe.c - a signal handler that calls malloc(), and the main program also calling malloc().
 * usage: unsafe [seconds] [threads]  -- fires SIGALRM every 50 us and counts how far it gets;
 * with "threads", an idle second thread exists, so glibc's malloc takes its locks */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t handled;

static void handler(int sig)
{
	(void)sig;
	char *p = malloc(4096);		/* NOT async-signal-safe */
	snprintf(p, 64, "tick");
	free(p);
	handled++;
}

static void *idle(void *arg) { (void)arg; pause(); return NULL; }

int main(int argc, char **argv)
{
	int seconds = argc > 1 ? atoi(argv[1]) : 5;
	if (argc > 2) {			/* a second thread: malloc stops assuming it is alone */
		pthread_t t;
		sigset_t all, old;
		sigfillset(&all);
		pthread_sigmask(SIG_BLOCK, &all, &old);	/* the idle thread must not take the signals */
		pthread_create(&t, NULL, idle, NULL);
		pthread_sigmask(SIG_SETMASK, &old, NULL);
	}
	struct sigaction sa = { .sa_handler = handler, .sa_flags = SA_RESTART };
	sigemptyset(&sa.sa_mask);
	sigaction(SIGALRM, &sa, NULL);
	struct itimerval it = { { 0, 50 }, { 0, 50 } };
	setitimer(ITIMER_REAL, &it, NULL);

	time_t end = time(NULL) + seconds;
	unsigned long loops = 0;
	while (time(NULL) < end) {
		void *v[16];
		for (int i = 0; i < 16; i++) v[i] = malloc(2048 + i * 512);	/* beyond the per-thread cache: takes the arena lock */
		for (int i = 0; i < 16; i++) free(v[i]);
		loops++;
		if (loops % 200000 == 0)
			fprintf(stderr, "%lu thousand loops, %d signals handled\n", loops / 1000, (int)handled);
	}
	printf("finished: %lu loops, %d signals handled\n", loops, (int)handled);
	return 0;
}
