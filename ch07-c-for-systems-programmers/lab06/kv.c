/* kv.c - a small parser with a bug that looks fine in review and passes simple tests. */
#include <string.h>
#include "kv.h"

static size_t trim(const char **s, size_t n)       /* strip spaces at both ends */
{
    while (n > 0 && **s == ' ') { (*s)++; n--; }
    while (n > 0 && (*s)[n - 1] == ' ') n--;
    return n;
}

int parse_kv(const char *line, size_t len, char *key, size_t keycap, char *val, size_t valcap)
{
    const char *eq = memchr(line, '=', len);
    if (!eq) return -1;

    const char *k = line;
    size_t klen = trim(&k, (size_t)(eq - line));
    const char *v = eq + 1;
    size_t vlen = trim(&v, len - (size_t)(eq - line) - 1);

    if (klen == 0 || klen > keycap || vlen > valcap) return -1;   /* BUG: forgets the '\0' */
    memcpy(key, k, klen);
    key[klen] = '\0';
    memcpy(val, v, vlen);
    val[vlen] = '\0';
    return 0;
}
