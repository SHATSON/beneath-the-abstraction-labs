/* landrun.c - run a command under a Landlock sandbox, unprivileged (Lab 11).
 * usage: landrun RW_DIR COMMAND [ARGS...]
 * The command may read and execute files under /usr, /lib, /lib64, /bin and /etc/ld.so.cache,
 * read and write under RW_DIR, and nothing else on the file system. TCP bind and connect are denied. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/landlock.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#define RO (LANDLOCK_ACCESS_FS_EXECUTE | LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR)
#define RW (RO | LANDLOCK_ACCESS_FS_WRITE_FILE | LANDLOCK_ACCESS_FS_REMOVE_FILE | LANDLOCK_ACCESS_FS_REMOVE_DIR | \
            LANDLOCK_ACCESS_FS_MAKE_REG | LANDLOCK_ACCESS_FS_MAKE_DIR | LANDLOCK_ACCESS_FS_TRUNCATE)
#define ALL_FS (RW | LANDLOCK_ACCESS_FS_MAKE_CHAR | LANDLOCK_ACCESS_FS_MAKE_SOCK | LANDLOCK_ACCESS_FS_MAKE_FIFO | \
                LANDLOCK_ACCESS_FS_MAKE_BLOCK | LANDLOCK_ACCESS_FS_MAKE_SYM | LANDLOCK_ACCESS_FS_REFER)

static void allow(int ruleset, const char *path, __u64 access) {
    struct landlock_path_beneath_attr pb = { .allowed_access = access, .parent_fd = open(path, O_PATH | O_CLOEXEC) };
    if (pb.parent_fd < 0) return;                       /* path absent on this system: skip */
    if (syscall(SYS_landlock_add_rule, ruleset, LANDLOCK_RULE_PATH_BENEATH, &pb, 0)) { perror(path); exit(1); }
    close(pb.parent_fd);
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: landrun RW_DIR COMMAND [ARGS...]\n"); return 2; }
    int abi = syscall(SYS_landlock_create_ruleset, NULL, 0, LANDLOCK_CREATE_RULESET_VERSION);
    if (abi < 4) { fprintf(stderr, "Landlock ABI %d: need 4 or later\n", abi); return 1; }
    struct landlock_ruleset_attr attr = { .handled_access_fs = ALL_FS,
        .handled_access_net = LANDLOCK_ACCESS_NET_BIND_TCP | LANDLOCK_ACCESS_NET_CONNECT_TCP };
    int rs = syscall(SYS_landlock_create_ruleset, &attr, sizeof attr, 0);
    if (rs < 0) { perror("landlock_create_ruleset"); return 1; }
    const char *ro[] = { "/usr", "/lib", "/lib64", "/bin", "/etc/ld.so.cache" };
    for (int i = 0; i < 5; i++) allow(rs, ro[i], ro[i][1] == 'e' ? LANDLOCK_ACCESS_FS_READ_FILE : RO);
    allow(rs, argv[1], RW);
    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) { perror("no_new_privs"); return 1; }
    if (syscall(SYS_landlock_restrict_self, rs, 0)) { perror("landlock_restrict_self"); return 1; }
    close(rs);
    fprintf(stderr, "landrun: Landlock ABI %d, sandbox active\n", abi);
    execvp(argv[2], argv + 2);
    perror(argv[2]); return 127;
}
