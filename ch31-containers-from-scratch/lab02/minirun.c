/* minirun.c - the smallest useful container runtime: new PID, mount, UTS, IPC and network
 * namespaces, a new root file system with pivot_root, and fresh /proc, /dev and /tmp.
 * Build: gcc -O2 -Wall -o minirun minirun.c
 * Usage: minirun [--keep-shared] ROOTFS HOSTNAME CMD [ARGS...]
 *   --keep-shared  skip making mounts private, to show why pivot_root then fails */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#define die(...) do { fprintf(stderr, "minirun: " __VA_ARGS__); fprintf(stderr, ": %s\n", strerror(errno)); exit(1); } while (0)

static int keep_shared;
static char *rootfs, *host, **cmd;

static void bind_dev(const char *name) {            /* bind one host device node into /dev */
    char src[64], dst[64];
    snprintf(src, sizeof src, "/.oldroot/dev/%s", name);
    snprintf(dst, sizeof dst, "/dev/%s", name);
    close(open(dst, O_CREAT | O_WRONLY, 0666));     /* a file to mount on */
    if (mount(src, dst, NULL, MS_BIND, NULL)) die("bind %s", src);
}

static int child(void *arg) {
    (void)arg;
    if (sethostname(host, strlen(host))) die("sethostname");
    /* Our mount namespace starts as a copy of the parent's, including "shared" propagation:
     * without this, mounts below would propagate back to the host, and pivot_root refuses. */
    if (!keep_shared && mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL)) die("make / private");
    if (mount(rootfs, rootfs, NULL, MS_BIND | MS_REC, NULL)) die("bind rootfs");  /* must be a mount point */
    if (chdir(rootfs)) die("chdir rootfs");
    mkdir(".oldroot", 0700);
    if (syscall(SYS_pivot_root, ".", ".oldroot")) die("pivot_root");
    if (chdir("/")) die("chdir /");
    /* fresh kernel file systems for the new PID namespace and a minimal /dev */
    if (mount("proc", "/proc", "proc", MS_NOSUID | MS_NOEXEC | MS_NODEV, NULL)) die("mount /proc");
    if (mount("tmpfs", "/dev", "tmpfs", MS_NOSUID | MS_STRICTATIME, "mode=755,size=64k")) die("mount /dev");
    const char *devs[] = {"null", "zero", "full", "random", "urandom", "tty"};
    for (unsigned i = 0; i < sizeof devs / sizeof *devs; i++) bind_dev(devs[i]);
    if (mount("tmpfs", "/tmp", "tmpfs", MS_NOSUID | MS_NODEV, "mode=1777")) die("mount /tmp");
    if (umount2("/.oldroot", MNT_DETACH)) die("umount old root");   /* the host disappears */
    rmdir("/.oldroot");
    execvp(cmd[0], cmd);
    die("exec %s", cmd[0]);
}

int main(int argc, char **argv) {
    int i = 1;
    if (i < argc && !strcmp(argv[i], "--keep-shared")) { keep_shared = 1; i++; }
    if (argc - i < 3) { fprintf(stderr, "usage: minirun [--keep-shared] ROOTFS HOSTNAME CMD...\n"); return 2; }
    rootfs = argv[i]; host = argv[i + 1]; cmd = &argv[i + 2];
    static char stack[1 << 20];
    int flags = CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWUTS | CLONE_NEWIPC | CLONE_NEWNET | SIGCHLD;
    pid_t pid = clone(child, stack + sizeof stack, flags, NULL);  /* stack grows down */
    if (pid < 0) die("clone");
    fprintf(stderr, "minirun: container started, host pid %d\n", pid);
    int status;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    fprintf(stderr, "minirun: container killed by signal %d\n", WTERMSIG(status));
    return 128 + WTERMSIG(status);
}
