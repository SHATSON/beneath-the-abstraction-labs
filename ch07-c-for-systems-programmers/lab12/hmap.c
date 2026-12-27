/* hmap.c - open addressing with linear probing and tombstones; grows at 70% load. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "hmap.h"

enum { EMPTY, FULL, DELETED };         /* DELETED = tombstone: keeps probe chains intact */

struct slot { char *key; long value; unsigned char state; };
struct hmap { struct slot *slots; size_t cap, len, used; };   /* used = FULL + DELETED */

static uint64_t hash(const char *s)    /* FNV-1a */
{
    uint64_t h = 14695981039346656037ULL;
    while (*s) { h ^= (unsigned char)*s++; h *= 1099511628211ULL; }
    return h;
}

hmap *hmap_new(void)
{
    hmap *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    m->cap = 8;
    m->slots = calloc(m->cap, sizeof *m->slots);
    if (!m->slots) { free(m); return NULL; }
    return m;
}

void hmap_free(hmap *m)
{
    if (!m) return;
    for (size_t i = 0; i < m->cap; i++)
        if (m->slots[i].state == FULL) free(m->slots[i].key);
    free(m->slots);
    free(m);
}

/* Index of the slot holding key, or (size_t)-1. */
static size_t find(const hmap *m, const char *key)
{
    size_t mask = m->cap - 1;
    for (size_t i = hash(key) & mask, n = 0; n < m->cap; i = (i + 1) & mask, n++) {
        if (m->slots[i].state == EMPTY) return (size_t)-1;
        if (m->slots[i].state == FULL && !strcmp(m->slots[i].key, key)) return i;
    }
    return (size_t)-1;
}

static int grow(hmap *m)
{
    size_t ncap = m->cap * 2;
    struct slot *ns = calloc(ncap, sizeof *ns);
    if (!ns) return -1;
    for (size_t i = 0; i < m->cap; i++) {
        if (m->slots[i].state != FULL) continue;           /* tombstones are dropped */
        size_t j = hash(m->slots[i].key) & (ncap - 1);
        while (ns[j].state == FULL) j = (j + 1) & (ncap - 1);
        ns[j] = m->slots[i];
    }
    free(m->slots);
    m->slots = ns;
    m->cap = ncap;
    m->used = m->len;
    return 0;
}

int hmap_put(hmap *m, const char *key, long value)
{
    size_t i = find(m, key);
    if (i != (size_t)-1) { m->slots[i].value = value; return 0; }
    if ((m->used + 1) * 10 > m->cap * 7 && grow(m) != 0) return -1;
    char *k = strdup(key);
    if (!k) return -1;
    size_t mask = m->cap - 1;
    i = hash(key) & mask;
    while (m->slots[i].state == FULL) i = (i + 1) & mask;   /* reuse a tombstone if found */
    if (m->slots[i].state == EMPTY) m->used++;
    m->slots[i] = (struct slot){ k, value, FULL };
    m->len++;
    return 0;
}

bool hmap_get(const hmap *m, const char *key, long *value)
{
    size_t i = find(m, key);
    if (i == (size_t)-1) return false;
    if (value) *value = m->slots[i].value;
    return true;
}

bool hmap_del(hmap *m, const char *key)
{
    size_t i = find(m, key);
    if (i == (size_t)-1) return false;
    free(m->slots[i].key);
    m->slots[i].key = NULL;
    m->slots[i].state = DELETED;
    m->len--;
    return true;
}

size_t hmap_len(const hmap *m) { return m->len; }
