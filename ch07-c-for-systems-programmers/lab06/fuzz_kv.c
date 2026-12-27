/* fuzz_kv.c - a libFuzzer harness: the fuzzer calls this with millions of generated inputs. */
#include <stdint.h>
#include <stddef.h>
#include "kv.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    char key[16], val[32];
    parse_kv((const char *)data, size, key, sizeof key, val, sizeof val);
    return 0;                                   /* crashes are what we're looking for */
}
