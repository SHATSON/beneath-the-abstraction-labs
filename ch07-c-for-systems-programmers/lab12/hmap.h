/* hmap.h - a string -> long hash map with open addressing (linear probing). */
#ifndef HMAP_H
#define HMAP_H
#include <stdbool.h>
#include <stddef.h>

typedef struct hmap hmap;              /* opaque: callers can't depend on the layout */

hmap  *hmap_new(void);
void   hmap_free(hmap *m);
int    hmap_put(hmap *m, const char *key, long value);   /* 0 ok, -1 out of memory */
bool   hmap_get(const hmap *m, const char *key, long *value);
bool   hmap_del(hmap *m, const char *key);
size_t hmap_len(const hmap *m);
#endif
