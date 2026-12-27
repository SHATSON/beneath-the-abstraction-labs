/* reqparse.c - parse an HTTP/1.1 request head from a file and print a summary (Lab 5).
 * usage: reqparse FILE     Exit 0 for a valid request, 1 for an invalid one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct request { char method[8], path[128]; int content_length, chunked; char trace[64]; };

static int parse_header(struct request *r, const char *line) {
    const char *colon = strchr(line, ':');
    if (!colon) return -1;
    size_t name_len = (size_t)(colon - line);
    const char *v = colon + 1;
    while (*v == ' ') v++;
    if (name_len == 14 && strncasecmp(line, "Content-Length", 14) == 0) {
        r->content_length = atoi(v);
    } else if (name_len == 17 && strncasecmp(line, "Transfer-Encoding", 17) == 0) {
        r->chunked = strcasecmp(v, "chunked") == 0;
    } else if (name_len == 7 && strncasecmp(line, "X-Trace", 7) == 0 && strcmp(r->method, "PATCH") == 0) {
        strcpy(r->trace, v);                       /* trace ids are "always" short */
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: reqparse FILE\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    struct request r = { .content_length = -1 };
    char line[1024];
    if (!fgets(line, sizeof line, f)) return 1;
    char version[16];
    if (sscanf(line, "%7s %127s %15s", r.method, r.path, version) != 3 || strcmp(version, "HTTP/1.1") != 0) return 1;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!*line) break;                          /* blank line ends the head */
        if (parse_header(&r, line) != 0) return 1;
    }
    fclose(f);
    printf("%s %s len=%d chunked=%d trace=%s\n", r.method, r.path, r.content_length, r.chunked, r.trace);
    return 0;
}
