/* fuzz_pkt.c - libFuzzer target for parse_packet, with an optional structure-aware mutator (Lab 6).
 * Built with -DCUSTOM_MUTATOR, it mutates only the payload and then repairs the length and CRC. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
int parse_packet(const uint8_t *buf, size_t n);
uint32_t crc32(const uint8_t *p, size_t n);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) { parse_packet(data, size); return 0; }

#ifdef CUSTOM_MUTATOR
size_t LLVMFuzzerMutate(uint8_t *data, size_t size, size_t max_size);

size_t LLVMFuzzerCustomMutator(uint8_t *data, size_t size, size_t max_size, unsigned int seed) {
    (void)seed;
    if (max_size < 10) return 0;
    size_t len = 0;
    if (size >= 10 && memcmp(data, "PKT1", 4) == 0) {            /* recover the payload, if any */
        len = (size_t)data[4] << 8 | data[5];
        if (6 + len + 4 > size) len = size - 10;
    }
    size_t cap = max_size - 10 < 0xffff ? max_size - 10 : 0xffff;
    memmove(data + 6, data + 6, len);                            /* payload stays in place */
    len = LLVMFuzzerMutate(data + 6, len, cap);                  /* let libFuzzer mutate just the payload */
    memcpy(data, "PKT1", 4);
    data[4] = (uint8_t)(len >> 8); data[5] = (uint8_t)len;
    uint32_t c = crc32(data + 6, len);
    data[6 + len] = c >> 24; data[7 + len] = c >> 16; data[8 + len] = c >> 8; data[9 + len] = (uint8_t)c;
    return len + 10;
}
#endif
