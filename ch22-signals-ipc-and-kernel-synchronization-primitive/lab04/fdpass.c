#define _GNU_SOURCE
/* fdpass.c - passing open file descriptors over a Unix socket with SCM_RIGHTS */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static void send_fds(int sock, const int *fds, int n)
{
	char byte = 'F';			/* at least one byte of real data must go with it */
	struct iovec iov = { &byte, 1 };
	union { char buf[CMSG_SPACE(8 * sizeof(int))]; struct cmsghdr align; } u;
	struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1,
			      .msg_control = u.buf, .msg_controllen = CMSG_SPACE(n * sizeof(int)) };
	struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
	c->cmsg_level = SOL_SOCKET;
	c->cmsg_type = SCM_RIGHTS;
	c->cmsg_len = CMSG_LEN(n * sizeof(int));
	memcpy(CMSG_DATA(c), fds, n * sizeof(int));
	if (sendmsg(sock, &msg, 0) < 0) { perror("sendmsg"); exit(1); }
}

/* receive up to max fds; returns how many arrived, and reports truncation */
static int recv_fds(int sock, int *fds, int max)
{
	char byte;
	struct iovec iov = { &byte, 1 };
	union { char buf[CMSG_SPACE(8 * sizeof(int))]; struct cmsghdr align; } u;
	struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1,
			      .msg_control = u.buf, .msg_controllen = CMSG_SPACE(max * sizeof(int)) };
	if (recvmsg(sock, &msg, MSG_CMSG_CLOEXEC) <= 0) { perror("recvmsg"); exit(1); }
	if (msg.msg_flags & MSG_CTRUNC)
		printf("   child: MSG_CTRUNC - the control buffer was too small\n");
	int n = 0;
	for (struct cmsghdr *c = CMSG_FIRSTHDR(&msg); c; c = CMSG_NXTHDR(&msg, c))
		if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_RIGHTS) {
			n = (c->cmsg_len - CMSG_LEN(0)) / sizeof(int);
			memcpy(fds, CMSG_DATA(c), n * sizeof(int));
		}
	return n;
}

static void show_fds(const char *who)
{
	char cmd[128];
	snprintf(cmd, sizeof cmd, "ls -l /proc/%d/fd | awk 'NR>1{print \"     \" $9, $10, $11}'", getpid());
	printf("   %s's descriptors:\n", who);
	fflush(stdout);
	if (system(cmd)) {}
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);	/* parent and child share the output */
	int sv[2];
	if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) < 0) { perror("socketpair"); return 1; }
	pid_t pid = fork();
	if (pid == 0) {				/* ---- child: the receiver ---- */
		close(sv[0]);
		int fds[8];
		char buf[64];

		/* 1 */
		int n = recv_fds(sv[1], fds, 8);
		ssize_t r = read(fds[0], buf, 10);
		printf("1. child got %d fd: number %d; read %zd bytes: \"%.*s\"\n", n, fds[0], r, (int)r, buf);
		printf("   child: offset is now %ld (shared with the parent's open file)\n", (long)lseek(fds[0], 0, SEEK_CUR));
		if (write(sv[1], "k", 1)) {}	/* tell the parent to look */
		if (read(sv[1], buf, 1)) {}	/* wait for the parent */
		close(fds[0]);

		/* 2 */
		n = recv_fds(sv[1], fds, 1);
		printf("2. child asked for at most 1 fd (CMSG_SPACE(sizeof(int)) = %zu bytes) and got %d:", CMSG_SPACE(sizeof(int)), n);
		for (int i = 0; i < n; i++)
			printf(" %d", fds[i]);
		printf("\n");
		show_fds("child");

		/* 3 */
		n = recv_fds(sv[1], fds, 8);
		dprintf(fds[0], "hello through a pipe the child never created\n");
		close(fds[0]);

		/* 4 */
		struct ucred cr;
		socklen_t len = sizeof cr;
		getsockopt(sv[1], SOL_SOCKET, SO_PEERCRED, &cr, &len);
		printf("4. SO_PEERCRED: the peer is pid %d uid %d gid %d (my parent is %d)\n",
		       cr.pid, cr.uid, cr.gid, getppid());
		_exit(0);
	}
	/* ---- parent: the sender ---- */
	close(sv[1]);
	char buf[64];

	/* 1. an open file: its offset travels with it */
	int fd = open("data.txt", O_RDONLY);
	ssize_t r = read(fd, buf, 6);
	printf("1. parent opened data.txt as fd %d, read %zd bytes: \"%.*s\"\n", fd, r, (int)r, buf);
	send_fds(sv[0], &fd, 1);
	if (read(sv[0], buf, 1)) {}
	printf("   parent: offset of its own fd %d is now %ld\n", fd, (long)lseek(fd, 0, SEEK_CUR));
	close(fd);
	if (write(sv[0], "k", 1)) {}

	/* 2. three fds sent, receiver has room for one */
	int three[3] = { open("data.txt", O_RDONLY), open("/dev/null", O_RDONLY), open("/etc/hostname", O_RDONLY) };
	send_fds(sv[0], three, 3);
	for (int i = 0; i < 3; i++) close(three[i]);

	/* 3. a pipe's write end */
	int p[2];
	if (pipe(p)) return 1;
	send_fds(sv[0], &p[1], 1);
	close(p[1]);				/* the only writer left is now in the child */
	r = read(p[0], buf, sizeof buf - 1);
	printf("3. parent read from its pipe: %.*s", (int)r, buf);
	waitpid(pid, NULL, 0);
	return 0;
}
