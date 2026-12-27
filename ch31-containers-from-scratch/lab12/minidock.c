/* minidock.c - a container runtime assembled from this chapter's parts: overlayfs over image
 * layers, namespaces, pivot_root, cgroup v2 limits, a veth on bridge br0, the Docker default
 * capability set, a seccomp deny-list, no_new_privs, and an init that reaps and forwards.
 * Build: gcc -O2 -Wall -o minidock minidock.c -lseccomp
 * Usage: minidock -n NAME -l LOWERDIRS [-m MEM] [-p PIDS] [-c CPU%] [-i IP] CMD [ARGS...] */
#define _GNU_SOURCE
#include <errno.h>
#include <stdarg.h>
#include <fcntl.h>
#include <linux/capability.h>
#include <sched.h>
#include <seccomp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#define die(...) do { fprintf(stderr, "minidock: " __VA_ARGS__); fprintf(stderr, ": %s\n", strerror(errno)); exit(1); } while (0)

static char *name, *lowers, *mem, *pids, *cpu, *ip, **cmd;
static char dir[256], cg[256];
static int sync_pipe[2];

static void put(const char *path, const char *val) {          /* write a string to a file */
    int fd = open(path, O_WRONLY);
    if (fd < 0 || write(fd, val, strlen(val)) < 0) die("write %s to %s", val, path);
    close(fd);
}
static void sh(const char *fmt, ...) {                          /* run a host command */
    char c[512]; va_list ap; va_start(ap, fmt); vsnprintf(c, sizeof c, fmt, ap); va_end(ap);
    if (system(c)) { errno = 0; die("command failed: %s", c); }
}

/* the Docker default capability set */
static const int keep[] = {CAP_CHOWN, CAP_DAC_OVERRIDE, CAP_FOWNER, CAP_FSETID, CAP_KILL,
    CAP_SETGID, CAP_SETUID, CAP_SETPCAP, CAP_NET_BIND_SERVICE, CAP_NET_RAW, CAP_SYS_CHROOT,
    CAP_MKNOD, CAP_AUDIT_WRITE, CAP_SETFCAP};

static void drop_caps(void) {
    unsigned long long mask = 0;
    for (unsigned i = 0; i < sizeof keep / sizeof *keep; i++) mask |= 1ULL << keep[i];
    for (int c = 0; c <= CAP_LAST_CAP; c++)                    /* bounding set: for good */
        if (!(mask & (1ULL << c)) && prctl(PR_CAPBSET_DROP, c, 0, 0, 0)) die("capbset drop %d", c);
    struct __user_cap_header_struct h = {_LINUX_CAPABILITY_VERSION_3, 0};
    struct __user_cap_data_struct d[2] = {{(unsigned)mask, (unsigned)mask, 0}, {(unsigned)(mask >> 32), (unsigned)(mask >> 32), 0}};
    if (syscall(SYS_capset, &h, d)) die("capset");             /* effective and permitted */
}

static void load_seccomp(void) {
    scmp_filter_ctx ctx = seccomp_init(SCMP_ACT_ALLOW);
    const char *deny[] = {"mount", "umount2", "unshare", "setns", "pivot_root", "ptrace", "bpf",
        "kexec_load", "init_module", "finit_module", "delete_module", "open_by_handle_at",
        "keyctl", "add_key", "request_key", "reboot", "swapon", "swapoff", "perf_event_open"};
    for (unsigned i = 0; i < sizeof deny / sizeof *deny; i++)
        seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EPERM), seccomp_syscall_resolve_name(deny[i]), 0);
    if (seccomp_load(ctx)) die("seccomp_load");
    seccomp_release(ctx);
}

static void bind_dev(const char *n) {
    char s[64], t[64];
    snprintf(s, sizeof s, "/.oldroot/dev/%s", n); snprintf(t, sizeof t, "/dev/%s", n);
    close(open(t, O_CREAT | O_WRONLY, 0666));
    if (mount(s, t, NULL, MS_BIND, NULL)) die("bind %s", s);
}

static volatile pid_t app;
static void forward(int sig) { if (app > 0) kill(app, sig); }

static int child(void *arg) {
    (void)arg;
    char c;
    close(sync_pipe[1]);
    if (read(sync_pipe[0], &c, 1) != 1) die("waiting for the parent");   /* cgroup and net ready */
    if (unshare(CLONE_NEWCGROUP)) die("cgroup namespace");     /* after joining our cgroup */
    if (sethostname(name, strlen(name))) die("sethostname");
    if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL)) die("make / private");
    char opts[1024], merged[300];
    snprintf(opts, sizeof opts, "lowerdir=%s,upperdir=%s/upper,workdir=%s/work", lowers, dir, dir);
    snprintf(merged, sizeof merged, "%s/merged", dir);
    if (mount("overlay", merged, "overlay", 0, opts)) die("mount overlay");
    if (chdir(merged)) die("chdir");
    mkdir(".oldroot", 0700); mkdir("proc", 0555); mkdir("dev", 0755); mkdir("tmp", 01777);
    if (syscall(SYS_pivot_root, ".", ".oldroot")) die("pivot_root");
    if (chdir("/")) die("chdir /");
    if (mount("proc", "/proc", "proc", MS_NOSUID | MS_NOEXEC | MS_NODEV, NULL)) die("mount /proc");
    if (mount("tmpfs", "/dev", "tmpfs", MS_NOSUID, "mode=755,size=64k")) die("mount /dev");
    const char *devs[] = {"null", "zero", "full", "random", "urandom"};
    for (unsigned i = 0; i < sizeof devs / sizeof *devs; i++) bind_dev(devs[i]);
    if (mount("tmpfs", "/tmp", "tmpfs", MS_NOSUID | MS_NODEV, "mode=1777")) die("mount /tmp");
    if (umount2("/.oldroot", MNT_DETACH)) die("umount old root");
    rmdir("/.oldroot");
    drop_caps();
    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) die("no_new_privs");
    load_seccomp();
    /* we are PID 1 now: run the command as a child, forward signals, reap everything */
    struct sigaction sa = {.sa_handler = forward};
    sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    app = fork();
    if (app == 0) { execvp(cmd[0], cmd); perror("minidock: exec"); _exit(127); }
    int st, code = 0;
    for (;;) {
        pid_t p = wait(&st);
        if (p < 0) { if (errno == EINTR) continue; break; }
        if (p == app) { code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st); break; }
    }
    return code;
}

int main(int argc, char **argv) {
    int o;
    while ((o = getopt(argc, argv, "+n:l:m:p:c:i:")) != -1)
        switch (o) {
        case 'n': name = optarg; break;  case 'l': lowers = optarg; break;
        case 'm': mem = optarg; break;   case 'p': pids = optarg; break;
        case 'c': cpu = optarg; break;   case 'i': ip = optarg; break;
        default: return 2;
        }
    if (!name || !lowers || optind >= argc) {
        fprintf(stderr, "usage: minidock -n NAME -l LOWERDIRS [-m MEM] [-p PIDS] [-c CPU%%] [-i IP] CMD...\n");
        return 2;
    }
    cmd = &argv[optind];
    snprintf(dir, sizeof dir, "/var/lib/minidock/c/%s", name);
    sh("rm -rf %s && mkdir -p %s/upper %s/work %s/merged", dir, dir, dir, dir);
    /* cgroup: /sys/fs/cgroup/minidock/NAME with the requested limits */
    put("/sys/fs/cgroup/cgroup.subtree_control", "+cpu +memory +pids");
    mkdir("/sys/fs/cgroup/minidock", 0755);
    put("/sys/fs/cgroup/minidock/cgroup.subtree_control", "+cpu +memory +pids");
    snprintf(cg, sizeof cg, "/sys/fs/cgroup/minidock/%s", name);
    if (mkdir(cg, 0755) && errno != EEXIST) die("mkdir %s", cg);
    char f[300], v[64];
    if (mem)  { snprintf(f, sizeof f, "%s/memory.max", cg); put(f, mem);
                snprintf(f, sizeof f, "%s/memory.swap.max", cg); put(f, "0"); }
    if (pids) { snprintf(f, sizeof f, "%s/pids.max", cg); put(f, pids); }
    if (cpu)  { snprintf(f, sizeof f, "%s/cpu.max", cg); snprintf(v, sizeof v, "%d 100000", atoi(cpu) * 1000); put(f, v); }

    if (pipe(sync_pipe)) die("pipe");
    static char stack[1 << 20];
    pid_t pid = clone(child, stack + sizeof stack,
                      CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWUTS | CLONE_NEWIPC | CLONE_NEWNET | SIGCHLD, NULL);
    if (pid < 0) die("clone");
    close(sync_pipe[0]);
    snprintf(f, sizeof f, "%s/cgroup.procs", cg); snprintf(v, sizeof v, "%d", pid); put(f, v);
    if (ip) {                                                    /* veth into bridge br0 */
        sh("ip link add md-%.10s type veth peer name eth0 netns %d", name, pid);
        sh("ip link set md-%.10s master br0 up", name);
        sh("nsenter -t %d -n sh -c 'ip addr add %s/24 dev eth0 && ip link set eth0 up && ip link set lo up && ip route add default via 10.31.0.1'", pid, ip);
    }
    if (write(sync_pipe[1], "x", 1) != 1) die("release child");
    close(sync_pipe[1]);
    int st;
    waitpid(pid, &st, 0);
    rmdir(cg);                                                   /* empty now: remove it */
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}
