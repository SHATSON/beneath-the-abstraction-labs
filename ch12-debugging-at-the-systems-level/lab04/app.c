/* app.c - fails with an unhelpful message, and is slow for no visible reason */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int load_config(void)
{
    char path[256];
    const char *home = getenv("HOME");
    const char *candidates[] = {"./app.conf", "/etc/app/app.conf", NULL};
    snprintf(path, sizeof path, "%s/.config/app/app.conf", home ? home : "");
    int fd = open(path, O_RDONLY);
    for (int i = 0; fd < 0 && candidates[i]; i++)
        fd = open(candidates[i], O_RDONLY);
    if (fd < 0) return -1;
    close(fd);
    return 0;
}

int main(void)
{
    if (load_config() != 0) {
        fprintf(stderr, "app: configuration error\n");   /* which file? which error? */
        return 1;
    }
    int out = open("report.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    for (int i = 0; i < 20000; i++) {                  /* one write per number */
        char line[16];
        int n = snprintf(line, sizeof line, "%d\n", i);
        if (write(out, line, n) != n) return 1;
    }
    close(out);
    puts("report written");
    return 0;
}
