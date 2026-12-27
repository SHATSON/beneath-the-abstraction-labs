/* fuzz_hmap.c - differential fuzzing: run a random sequence of operations on hmap and on
 * a trivially correct reference (an array indexed by key number), and compare. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "hmap.h"

#define KEYS 64                        /* small key space: lots of collisions and reuse */

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    hmap *m = hmap_new();
    long ref[KEYS];
    int present[KEYS] = {0};
    size_t count = 0;
    char key[16];
    for (size_t i = 0; i + 1 < size; i += 2) {
        int op = data[i] % 3, k = data[i + 1] % KEYS;
        snprintf(key, sizeof key, "key%d", k);
        long v;
        if (op == 0) {                                  /* put */
            if (hmap_put(m, key, (long)i) != 0) abort();
            if (!present[k]) count++;
            present[k] = 1; ref[k] = (long)i;
        } else if (op == 1) {                           /* delete */
            if (hmap_del(m, key) != present[k]) abort();
            if (present[k]) count--;
            present[k] = 0;
        } else {                                        /* get */
            int found = hmap_get(m, key, &v);
            if (found != present[k] || (found && v != ref[k])) abort();
        }
        if (hmap_len(m) != count) abort();
    }
    hmap_free(m);
    return 0;
}
