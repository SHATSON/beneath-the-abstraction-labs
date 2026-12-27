/* files.c - a WASI program that uses the file system: list a directory, read a file, write a
 * file, and try to escape the directory it was given.
 * Build: clang --target=wasm32-wasi -O2 -o files.wasm files.c
 * Run:   wasmtime --dir ./data::/data files.wasm */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void try_open(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { printf("  open %-28s -> %s\n", path, strerror(errno)); return; }
    char line[80] = "";
    if (!fgets(line, sizeof line, f)) line[0] = 0;
    line[strcspn(line, "\n")] = 0;
    printf("  open %-28s -> ok: \"%s\"\n", path, line);
    fclose(f);
}

int main(void) {
    printf("listing /data:\n");
    DIR *d = opendir("/data");
    if (!d) { printf("  opendir /data: %s\n", strerror(errno)); }
    else { struct dirent *e; while ((e = readdir(d))) if (e->d_name[0] != '.') printf("  %s\n", e->d_name); closedir(d); }
    FILE *out = fopen("/data/written-by-wasm.txt", "w");
    if (out) { fprintf(out, "hello from inside the sandbox\n"); fclose(out); printf("wrote /data/written-by-wasm.txt\n"); }
    else printf("write failed: %s\n", strerror(errno));
    printf("reading:\n");
    try_open("/data/notes.txt");
    try_open("/data/../../etc/passwd");      /* climbing out of the preopened directory */
    try_open("/etc/passwd");                 /* a path that was never granted */
    try_open("notes.txt");                   /* relative: resolved against preopens by wasi-libc */
    printf("environment: HOME=%s\n", getenv("HOME") ? getenv("HOME") : "(unset)");
    return 0;
}
