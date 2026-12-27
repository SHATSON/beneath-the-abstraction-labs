/* test_kv.c - ordinary unit tests. They all pass. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "kv.h"

static int ok(const char *line, const char *k, const char *v)
{
    char key[16], val[32];
    if (parse_kv(line, strlen(line), key, sizeof key, val, sizeof val) != 0) return 0;
    return !strcmp(key, k) && !strcmp(val, v);
}
static int bad(const char *line)
{
    char key[16], val[32];
    return parse_kv(line, strlen(line), key, sizeof key, val, sizeof val) != 0;
}

int main(void)
{
    assert(ok("name=alice", "name", "alice"));
    assert(ok("  port = 8080  ", "port", "8080"));
    assert(ok("empty=", "empty", ""));
    assert(ok("a=b=c", "a", "b=c"));
    assert(bad("no equals sign"));
    assert(bad("=value"));
    assert(bad("this_key_is_far_too_long_for_the_buffer=1"));
    puts("all 7 tests passed");
    return 0;
}
