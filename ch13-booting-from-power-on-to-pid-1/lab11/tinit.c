/* tinit.c - a tiny but correct PID 1: mounts the API filesystems, starts a shell on the
 * console and restarts it when it exits, reaps every orphan, powers off on SIGTERM. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void mnt(const char *src, const char *dst, const char *type)
{
    mkdir(dst, 0755);
    if (mount(src, dst, type, 0, NULL) < 0 && errno != EBUSY)
        fprintf(stderr, "tinit: mount %s: %s\n", dst, strerror(errno));
}

static time_t shell_started;

static pid_t spawn_shell(void)
{
    shell_started = time(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        sigset_t none;                       /* the child must not inherit our blocked mask */
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        setsid();                            /* new session...                   */
        int fd = open("/dev/console", O_RDWR);
        ioctl(fd, TIOCSCTTY, 1);             /* ...with the console as its terminal */
        dup2(fd, 0); dup2(fd, 1); dup2(fd, 2);
        if (fd > 2) close(fd);
        execl("/bin/sh", "sh", NULL);
        perror("tinit: exec /bin/sh");
        _exit(127);
    }
    printf("tinit: started shell, pid %d\n", pid);
    return pid;
}

static void shutdown_all(void)
{
    printf("tinit: SIGTERM -> stopping all processes\n");
    kill(-1, SIGTERM);                       /* -1: every process except PID 1 */
    sleep(1);
    kill(-1, SIGKILL);
    while (waitpid(-1, NULL, WNOHANG) > 0) ;
    sync();
    printf("tinit: powering off\n");
    reboot(RB_POWER_OFF);
}

int main(void)
{
    if (getpid() != 1) { fprintf(stderr, "tinit: must run as PID 1\n"); return 1; }
    setvbuf(stdout, NULL, _IONBF, 0);
    mnt("proc", "/proc", "proc");
    mnt("sysfs", "/sys", "sysfs");
    mnt("devtmpfs", "/dev", "devtmpfs");
    mnt("tmpfs", "/run", "tmpfs");
    reboot(RB_DISABLE_CAD);                  /* Ctrl-Alt-Del sends us SIGINT instead of rebooting */

    /* Block the signals we care about and collect them synchronously with sigwait:
     * no handler runs at a random moment, so no async-signal-safety pitfalls. */
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGCHLD);
    sigaddset(&set, SIGTERM);
    sigaddset(&set, SIGINT);
    sigprocmask(SIG_BLOCK, &set, NULL);

    pid_t shell = spawn_shell();
    for (;;) {
        int sig;
        sigwait(&set, &sig);
        if (sig == SIGTERM) shutdown_all();
        if (sig == SIGINT) { printf("tinit: Ctrl-Alt-Del ignored\n"); continue; }
        /* SIGCHLD: one signal may stand for many exits, so reap in a loop. */
        int status;
        pid_t pid;
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
            if (pid == shell) {
                printf("tinit: shell exited (status %d), restarting\n", WEXITSTATUS(status));
                if (time(NULL) - shell_started < 2) {      /* died at once: don't spin */
                    printf("tinit: shell is respawning too fast, waiting 5 s\n");
                    sleep(5);
                }
                shell = spawn_shell();
            } else {
                printf("tinit: reaped orphan pid %d\n", pid);
            }
        }
    }
}
