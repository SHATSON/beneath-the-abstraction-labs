/* test_hmap.c - unit tests for hmap. */
#include <assert.h>
#include <stdio.h>
#include "hmap.h"

int main(void)
{
    hmap *m = hmap_new();
    long v;
    assert(hmap_len(m) == 0 && !hmap_get(m, "missing", &v));
    assert(hmap_put(m, "one", 1) == 0 && hmap_put(m, "two", 2) == 0);
    assert(hmap_get(m, "one", &v) && v == 1);
    assert(hmap_put(m, "one", 11) == 0 && hmap_get(m, "one", &v) && v == 11);   /* update */
    assert(hmap_len(m) == 2);
    assert(hmap_del(m, "one") && !hmap_get(m, "one", &v) && !hmap_del(m, "one"));
    char key[32];
    for (int i = 0; i < 10000; i++) { snprintf(key, sizeof key, "k%d", i); assert(hmap_put(m, key, i) == 0); }
    for (int i = 0; i < 10000; i += 2) { snprintf(key, sizeof key, "k%d", i); assert(hmap_del(m, key)); }
    for (int i = 0; i < 10000; i++) {
        snprintf(key, sizeof key, "k%d", i);
        assert(hmap_get(m, key, &v) == (i % 2 == 1) && (i % 2 == 0 || v == i));
    }
    assert(hmap_len(m) == 5000 + 1);                               /* + "two" */
    hmap_free(m);
    puts("all tests passed");
    return 0;
}
