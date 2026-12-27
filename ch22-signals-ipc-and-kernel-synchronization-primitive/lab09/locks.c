#define _GNU_SOURCE
/* locks.c - seven experiments with flock(2), POSIX fcntl locks and OFD locks */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define F "lockfile"

static int setlk(int fd, int cmd, short type, off_t start, off_t len)
{
	struct flock fl = { .l_type = type, .l_whence = SEEK_SET, .l_start = start, .l_len = len };
	return fcntl(fd, cmd, &fl) == 0 ? 0 : -errno;
}

/* fork a child that tries a lock and reports; returns its verdict */
static const char *probe(const char *kind)
{
	int p[2];
	char buf[64] = "";
	if (pipe(p)) exit(1);
	if (fork() == 0) {
		int fd = open(F, O_RDWR);
		int r;
		if (!strcmp(kind, "flock"))
			r = flock(fd, LOCK_EX | LOCK_NB) ? -errno : 0;
		else
			r = setlk(fd, F_SETLK, F_WRLCK, 0, 0);
		dprintf(p[1], "%s", r == 0 ? "got it" : strerrorname_np(-r));
		_exit(0);
	}
	close(p[1]);
	if (read(p[0], buf, sizeof buf - 1) < 0) {}
	close(p[0]);
	wait(NULL);
	static char out[64];
	snprintf(out, sizeof out, "%s", buf);
	return out;
}

static void show_proc_locks(void)
{
	char cmd[160];
	struct stat st;				/* /proc/locks names the file by device:inode */
	stat(F, &st);
	snprintf(cmd, sizeof cmd, "grep ':%lu ' /proc/locks | sed 's/^/     /'", (unsigned long)st.st_ino);
	fflush(stdout);
	if (system(cmd)) {}
}

static void *thread_try(void *arg)
{
	long ofd = (long)arg;
	int fd = open(F, O_RDWR);
	int r = setlk(fd, ofd ? F_OFD_SETLK : F_SETLK, F_WRLCK, 0, 0);
	printf("   second thread, own fd, %s: %s\n", ofd ? "F_OFD_SETLK" : "F_SETLK",
	       r == 0 ? "got it" : strerrorname_np(-r));
	close(fd);
	return NULL;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	int fd = open(F, O_RDWR | O_CREAT | O_TRUNC, 0644);
	if (write(fd, "0123456789", 10) != 10) return 1;

	printf("1. flock(LOCK_EX) held; another process tries flock: %s\n", (flock(fd, LOCK_EX), probe("flock")));
	printf("   ... and tries an fcntl write lock on the whole file: %s\n", probe("fcntl"));
	show_proc_locks();
	flock(fd, LOCK_UN);

	printf("2. fcntl write lock held; another process tries fcntl: %s\n",
	       (setlk(fd, F_SETLK, F_WRLCK, 0, 0), probe("fcntl")));
	int other = open(F, O_RDONLY);		/* e.g. a library that reads the file */
	close(other);
	printf("   after opening and closing the file through a second fd: %s\n", probe("fcntl"));

	printf("3. locks and fork\n");
	setlk(fd, F_SETLK, F_WRLCK, 0, 0);
	flock(fd, LOCK_EX);
	if (fork() == 0) {			/* the child shares the open file description */
		int r = setlk(fd, F_SETLK, F_WRLCK, 0, 0);
		printf("   child, inherited fd: fcntl lock %s; ", r == 0 ? "got it" : strerrorname_np(-r));
		flock(fd, LOCK_UN);		/* releases the flock for the parent too */
		printf("child ran flock(LOCK_UN)\n");
		_exit(0);
	}
	wait(NULL);
	printf("   now another process tries flock: %s\n", probe("flock"));
	setlk(fd, F_SETLK, F_UNLCK, 0, 0);

	printf("4. byte ranges: parent locks bytes 0-4, another process tries bytes 5-9 and 0-9\n");
	setlk(fd, F_SETLK, F_WRLCK, 0, 5);
	if (fork() == 0) {
		int fd2 = open(F, O_RDWR);
		int a = setlk(fd2, F_SETLK, F_WRLCK, 5, 5), b = setlk(fd2, F_SETLK, F_WRLCK, 0, 10);
		printf("   bytes 5-9: %s; bytes 0-9: %s\n", a ? strerrorname_np(-a) : "got it", b ? strerrorname_np(-b) : "got it");
		show_proc_locks();
		_exit(0);
	}
	wait(NULL);

	printf("5. deadlock: parent holds 0-4 and wants 5-9; child holds 5-9 and wants 0-4\n");
	int go[2];
	if (pipe(go)) return 1;
	pid_t c = fork();
	if (c == 0) {
		int fd2 = open(F, O_RDWR);
		setlk(fd2, F_SETLK, F_WRLCK, 5, 5);
		if (write(go[1], "x", 1)) {}
		sleep(1);
		int r = setlk(fd2, F_SETLKW, F_WRLCK, 0, 5);
		printf("   child F_SETLKW 0-4: %s\n", r ? strerrorname_np(-r) : "got it");
		_exit(0);
	}
	char ch;
	if (read(go[0], &ch, 1)) {}
	int r = setlk(fd, F_SETLKW, F_WRLCK, 5, 5);	/* blocks until the child's request fails */
	printf("   parent F_SETLKW 5-9: %s\n", r ? strerrorname_np(-r) : "got it");
	waitpid(c, NULL, 0);
	setlk(fd, F_SETLK, F_UNLCK, 0, 0);

	printf("6. threads: the main thread holds a write lock\n");
	pthread_t t;
	setlk(fd, F_SETLK, F_WRLCK, 0, 0);
	pthread_create(&t, NULL, thread_try, (void *)0); pthread_join(t, NULL);
	setlk(fd, F_SETLK, F_UNLCK, 0, 0);
	setlk(fd, F_OFD_SETLK, F_WRLCK, 0, 0);
	printf("   (now the main thread holds an OFD lock instead)\n");
	pthread_create(&t, NULL, thread_try, (void *)1); pthread_join(t, NULL);
	int other2 = open(F, O_RDONLY); close(other2);
	printf("   OFD lock after opening and closing a second fd; another process: %s\n", probe("fcntl"));

	printf("7. advisory: while the OFD lock is held, another process writes without asking\n");
	if (fork() == 0) {
		int fd2 = open(F, O_WRONLY);
		ssize_t n = pwrite(fd2, "XX", 2, 0);
		printf("   pwrite returned %zd\n", n);
		_exit(0);
	}
	wait(NULL);
	char buf[11] = "";
	if (pread(fd, buf, 10, 0) < 0) {}
	printf("   file now: %s\n", buf);
	return 0;
}
