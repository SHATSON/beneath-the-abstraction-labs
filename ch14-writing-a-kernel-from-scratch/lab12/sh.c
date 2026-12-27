/* sh.c - a small shell: run programs from /bin, with arguments, quotes and > redirection */
#include "lib/ulib.h"

#define MAXARGS 16

/* Split a line into words; "double quotes" group words. Returns the word count. */
static int parse(char *s, char **argv)
{
    int argc = 0;
    while (*s && argc < MAXARGS) {
        while (*s == ' ' || *s == '\t' || *s == '\n') *s++ = 0;
        if (!*s) break;
        if (*s == '"') {
            argv[argc++] = ++s;
            while (*s && *s != '"') s++;
            if (*s) *s++ = 0;
        } else {
            argv[argc++] = s;
            while (*s && *s != ' ' && *s != '\t' && *s != '\n') s++;
        }
    }
    argv[argc] = 0;
    return argc;
}

static void run(int argc, char **argv)
{
    char *out = 0;                               /* "cmd args > file" */
    if (argc >= 3 && !strcmp(argv[argc - 2], ">")) { out = argv[argc - 1]; argv[argc - 2] = 0; argc -= 2; }

    char path[64] = "/bin/";
    if (argv[0][0] == '/') path[0] = 0;
    int n = strlen(path);
    for (int i = 0; argv[0][i] && n < 63; i++) path[n++] = argv[0][i];
    path[n] = 0;

    int saved = -1;
    if (out) {                                   /* point fd 1 at the file while the child starts */
        int fd = open(out, O_WRONLY | O_CREAT | O_TRUNC);
        if (fd < 0) { printf("sh: %s: error %d\n", out, fd); return; }
        saved = dup(1);
        dup2(fd, 1);
        close(fd);
    }
    int pid = spawn(path, argv);
    if (saved >= 0) { dup2(saved, 1); close(saved); }
    if (pid < 0) { printf("sh: %s: %s\n", argv[0], pid == -2 ? "command not found" : "cannot run"); return; }
    int status = wait(pid);
    if (status) printf("[exit status %d]\n", status);
}

int main(void)
{
    char line[256], *argv[MAXARGS + 1];
    int fd = open("/etc/motd", O_RDONLY);
    if (fd >= 0) { int64_t n = read(fd, line, sizeof line); if (n > 0) write(1, line, n); close(fd); }
    for (;;) {
        printf("bta$ ");
        int64_t n = read(0, line, sizeof line - 1);
        if (n <= 0) continue;
        line[n] = 0;
        int argc = parse(line, argv);
        if (!argc) continue;
        if (!strcmp(argv[0], "exit")) return argc > 1 ? atoi(argv[1]) : 0;
        if (!strcmp(argv[0], "help")) { printf("built in: help, exit [n]. Programs are in /bin: try ls /bin\n"); continue; }
        run(argc, argv);
    }
}
