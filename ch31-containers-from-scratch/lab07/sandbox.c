/* sandbox.c - run a command under a seccomp filter built with libseccomp: most system calls
 * are allowed, a few container-escape favourites fail with EPERM, and one kills the process.
 * Build: gcc -O2 -Wall -o sandbox sandbox.c -lseccomp
 * Usage: sandbox [--dump] CMD [ARGS...]     --dump prints the generated filter and exits */
#include <errno.h>
#include <seccomp.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

int main(int argc, char **argv) {
    int dump = argc > 1 && !strcmp(argv[1], "--dump");
    if (argc < 2 + dump && !dump) { fprintf(stderr, "usage: sandbox [--dump] CMD...\n"); return 2; }
    scmp_filter_ctx ctx = seccomp_init(SCMP_ACT_ALLOW);           /* default: allow */
    const char *eperm[] = {"mount", "umount2", "unshare", "setns", "ptrace", "kexec_load",
                           "open_by_handle_at", "init_module", "finit_module", "bpf", "keyctl"};
    for (unsigned i = 0; i < sizeof eperm / sizeof *eperm; i++)
        seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EPERM), seccomp_syscall_resolve_name(eperm[i]), 0);
    /* an argument filter: mkdir is allowed, except with mode 0777 */
    seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EACCES), SCMP_SYS(mkdir), 1, SCMP_A1(SCMP_CMP_EQ, 0777));
    seccomp_rule_add(ctx, SCMP_ACT_KILL_PROCESS, SCMP_SYS(reboot), 0); /* this one is fatal */
    if (dump) { seccomp_export_pfc(ctx, STDOUT_FILENO); return 0; }
    /* Without CAP_SYS_ADMIN the kernel insists on no_new_privs first (libseccomp sets it by
     * default): a setuid binary run later must not gain privileges inside a filter it can't see. */
    if (seccomp_load(ctx)) { perror("seccomp_load"); return 1; }
    seccomp_release(ctx);
    execvp(argv[1], argv + 1);
    perror("exec");
    return 127;
}
