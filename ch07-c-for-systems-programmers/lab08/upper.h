#ifndef UPPER_H
#define UPPER_H
#define BUFSZ 4096
/* Returns 0 on success, -1 on any failure (errno says why). */
int copy_upper(const char *in_path, const char *out_path);
#endif
