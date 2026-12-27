/* upper.c - uppercase stdin to stdout inside a seccomp-bpf sandbox (Lab 10).
 * After setup, the process may only read, write, and exit.  argv[1] picks what a "compromised"
 * version would then try: open a file, or run a program.  argv[2] = "kill" (default) or "errno". */
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <seccomp.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

static void sandbox(int errno_mode) {
    uint32_t deny = errno_mode ? SCMP_ACT_ERRNO(EPERM) : SCMP_ACT_KILL_PROCESS;
    scmp_filter_ctx ctx = seccomp_init(deny);                  /* default: deny everything */
    seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(read), 0);
    seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(write), 0);
    seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(exit_group), 0);
    if (getenv("SHOW_FILTER")) seccomp_export_pfc(ctx, 2);       /* print the filter as pseudo-code */
    if (seccomp_load(ctx) != 0) { perror("seccomp_load"); _exit(1); }
    seccomp_release(ctx);
}

int main(int argc, char **argv) {
    const char *misbehave = argc > 1 ? argv[1] : "none";
    char buf[4096];
    setvbuf(stdout, NULL, _IONBF, 0);                          /* no malloc'd buffer later */
    sandbox(argc > 2 && strcmp(argv[2], "errno") == 0);
    if (!strcmp(misbehave, "open")) {
        int fd = open("/etc/hostname", O_RDONLY);
        dprintf(2, "open returned %d (%s)\n", fd, fd < 0 ? strerror(errno) : "ok");
    }
    if (!strcmp(misbehave, "exec")) {
        char *args[] = { "/bin/true", NULL };
        execv(args[0], args);
        dprintf(2, "execv failed: %s\n", strerror(errno));
    }
    ssize_t n;
    while ((n = read(0, buf, sizeof buf)) > 0) {
        for (ssize_t i = 0; i < n; i++) buf[i] = toupper((unsigned char)buf[i]);
        if (write(1, buf, n) != n) return 1;
    }
    return 0;
}
