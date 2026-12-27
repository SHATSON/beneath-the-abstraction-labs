/* kv.h - parse one "key=value" line into caller-provided buffers. */
#ifndef KV_H
#define KV_H
#include <stddef.h>

/* Returns 0 on success, -1 if the line is malformed or a part doesn't fit. Leading and
 * trailing spaces around key and value are removed. */
int parse_kv(const char *line, size_t len, char *key, size_t keycap, char *val, size_t valcap);
#endif
