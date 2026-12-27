/* sysemu.c - what a user-space kernel costs: time one system call (getppid) when it is
 *   native      handled by the host kernel directly
 *   seccomp     passed through a seccomp-BPF filter that allows it (the cost of filtering)
 *   notify      intercepted by seccomp user notification and answered by a supervisor
 *   sysemu      intercepted with ptrace(PTRACE_SYSEMU) and emulated by a tracer, the way
 *               gVisor's ptrace platform runs every system call in its user-space kernel
 * Build: gcc -O2 -Wall -o sysemu sysemu.c      Usage: sysemu MODE [ITERATIONS] */
#define _GNU_SOURCE
#include <errno.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/ptrace.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define FAKE_PPID 4242                       /* what our "user-space kernel" answers */

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static long loop(long n) {                   /* the workload: n raw getppid system calls */
    long r = 0;
    for (long i = 0; i < n; i++) r = syscall(SYS_getppid);
    return r;
}

static int install_filter(unsigned action_for_getppid) {   /* allow everything; getppid -> action */
    struct sock_filter f[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_getppid, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, action_for_getppid),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
    };
    struct sock_fprog prog = {sizeof f / sizeof *f, f};
    prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    return syscall(SYS_seccomp, SECCOMP_SET_MODE_FILTER,
                   action_for_getppid == SECCOMP_RET_USER_NOTIF ? SECCOMP_FILTER_FLAG_NEW_LISTENER : 0, &prog);
}

static void send_fd(int sock, int fd) {      /* pass the notification fd to the supervisor */
    char buf[CMSG_SPACE(sizeof fd)] = {0}; char b = 0;
    struct iovec io = {&b, 1};
    struct msghdr m = {.msg_iov = &io, .msg_iovlen = 1, .msg_control = buf, .msg_controllen = sizeof buf};
    struct cmsghdr *c = CMSG_FIRSTHDR(&m);
    c->cmsg_level = SOL_SOCKET; c->cmsg_type = SCM_RIGHTS; c->cmsg_len = CMSG_LEN(sizeof fd);
    memcpy(CMSG_DATA(c), &fd, sizeof fd);
    sendmsg(sock, &m, 0);
}
static int recv_fd(int sock) {
    char buf[CMSG_SPACE(sizeof(int))]; char b;
    struct iovec io = {&b, 1};
    struct msghdr m = {.msg_iov = &io, .msg_iovlen = 1, .msg_control = buf, .msg_controllen = sizeof buf};
    if (recvmsg(sock, &m, 0) < 0) return -1;
    int fd; memcpy(&fd, CMSG_DATA(CMSG_FIRSTHDR(&m)), sizeof fd); return fd;
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "native";
    long n = argc > 2 ? atol(argv[2]) : 200000;
    double t0, t1; long r;

    if (!strcmp(mode, "native") || !strcmp(mode, "seccomp")) {
        if (!strcmp(mode, "seccomp") && install_filter(SECCOMP_RET_ALLOW)) { perror("seccomp"); return 1; }
        t0 = now(); r = loop(n); t1 = now();
    } else if (!strcmp(mode, "notify")) {
        int sv[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
        pid_t child = fork();
        if (child == 0) {                        /* the sandboxed workload */
            int lfd = install_filter(SECCOMP_RET_USER_NOTIF);
            if (lfd < 0) { perror("seccomp notify"); _exit(1); }
            send_fd(sv[0], lfd); close(lfd);
            double a = now(); long v = loop(n); double b = now();
            printf("%-8s %8.0f ns per call (getppid returned %ld)\n", mode, (b - a) / n * 1e9, v); fflush(stdout);
            _exit(0);
        }
        int lfd = recv_fd(sv[1]);                /* the supervisor: answer every notification */
        struct seccomp_notif *req = calloc(1, 4096); struct seccomp_notif_resp *resp = calloc(1, 4096);
        for (long i = 0; i < n; i++) {
            memset(req, 0, sizeof *req);
            if (ioctl(lfd, SECCOMP_IOCTL_NOTIF_RECV, req)) { perror("NOTIF_RECV"); break; }
            resp->id = req->id; resp->val = FAKE_PPID; resp->error = 0; resp->flags = 0;
            if (ioctl(lfd, SECCOMP_IOCTL_NOTIF_SEND, resp)) { perror("NOTIF_SEND"); break; }
        }
        waitpid(child, NULL, 0);
        return 0;
    } else if (!strcmp(mode, "sysemu")) {
        pid_t child = fork();
        if (child == 0) {                        /* the workload, stopped until traced */
            ptrace(PTRACE_TRACEME, 0, 0, 0); raise(SIGSTOP);
            double a = now(); long v = loop(n); double b = now();
            printf("%-8s %8.0f ns per call (getppid returned %ld)\n", mode, (b - a) / n * 1e9, v); fflush(stdout);
            _exit(0);
        }
        int st; waitpid(child, &st, 0);
        ptrace(PTRACE_SETOPTIONS, child, 0, PTRACE_O_EXITKILL);
        long emulated = 0, passed = 0;
        for (;;) {                               /* the tracer is the "kernel" for the child */
            if (ptrace(PTRACE_SYSEMU, child, 0, 0)) break;     /* run to the next syscall entry */
            if (waitpid(child, &st, 0) < 0 || WIFEXITED(st)) break;
            struct user_regs_struct regs;
            ptrace(PTRACE_GETREGS, child, 0, &regs);
            if (regs.orig_rax == SYS_getppid) {  /* emulate it: set the result, never enter the kernel */
                regs.rax = FAKE_PPID; ptrace(PTRACE_SETREGS, child, 0, &regs); emulated++;
            } else {                             /* anything else: let the real kernel do it */
                regs.rax = regs.orig_rax; ptrace(PTRACE_SETREGS, child, 0, &regs);
                regs.rip -= 2;                   /* re-execute the 2-byte syscall instruction */
                ptrace(PTRACE_SETREGS, child, 0, &regs);
                ptrace(PTRACE_SYSCALL, child, 0, 0); waitpid(child, &st, 0);   /* entry */
                ptrace(PTRACE_SYSCALL, child, 0, 0); waitpid(child, &st, 0);   /* exit */
                passed++;
                if (WIFEXITED(st)) break;
            }
        }
        fprintf(stderr, "tracer: %ld calls emulated, %ld passed to the host kernel\n", emulated, passed);
        return 0;
    } else { fprintf(stderr, "unknown mode %s\n", mode); return 2; }
    printf("%-8s %8.0f ns per call (getppid returned %ld)\n", mode, (t1 - t0) / n * 1e9, r);
    return 0;
}
