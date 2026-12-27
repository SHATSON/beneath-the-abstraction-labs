/* filetest.c - exercise the file system calls */
#include "lib/ulib.h"

static void show(const char *path)
{
    char buf[256];
    int fd = open(path, O_RDONLY);
    if (fd < 0) { printf("open %s: error %d\n", path, fd); return; }
    int64_t n = read(fd, buf, sizeof buf - 1);
    buf[n > 0 ? n : 0] = 0;
    printf("--- %s (%ld bytes) ---\n%s", path, n, buf);
    close(fd);
}

int main(void)
{
    show("/etc/motd");
    int fd = open("/tmp/notes", O_WRONLY | O_CREAT | O_TRUNC);
    printf("open(/tmp/notes, O_CREAT) = fd %d\n", fd);
    fprintf(fd, "first line, written by pid %d\n", getpid());
    close(fd);
    fd = open("/tmp/notes", O_WRONLY | O_APPEND);
    write(fd, "second line, appended\n", 22);
    close(fd);
    show("/tmp/notes");

    char name[32];
    for (int i = 0; ; i++) {
        int64_t size = readdir("/bin", i, name);
        if (size < 0) break;
        printf("/bin/%-12s %6ld bytes\n", name, size);
    }
    printf("write to a read-only descriptor: %ld\n", write(open("/etc/motd", O_RDONLY), "x", 1));
    printf("open a missing file: %d\n", open("/nope", O_RDONLY));
    int u = unlink("/tmp/notes");                /* sequenced: see the text */
    printf("unlink /tmp/notes: %d, then open: %d\n", u, open("/tmp/notes", O_RDONLY));
    printf("unlink /bin (not empty): %d\n", unlink("/bin"));
    return 0;
}
