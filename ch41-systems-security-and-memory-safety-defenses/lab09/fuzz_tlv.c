/* fuzz_tlv.c - libFuzzer entry point: libFuzzer calls this with each generated input. */
#include <stddef.h>
#include <stdint.h>
struct summary;
int parse_tlv(const uint8_t *buf, size_t n, void *out);
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    struct { uint32_t c; size_t l; char label[32]; } s;
    parse_tlv(data, size, &s);
    return 0;
}
