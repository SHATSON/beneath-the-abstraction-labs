/* tlv.c - a parser for a small binary record format (Lab 9).
 * Format: "TLV1", then records of [type:1][len:1][value:len].
 *   type 1: 32-bit big-endian counter      type 2: UTF-8 name (any length up to 255)
 *   type 3: label, copied into a fixed 32-byte field for display
 * Returns the number of records parsed, or -1 on a malformed input. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>

struct summary { uint32_t counter; size_t name_len; char label[32]; };

int parse_tlv(const uint8_t *buf, size_t n, struct summary *out) {
    if (n < 4 || memcmp(buf, "TLV1", 4) != 0) return -1;
    size_t i = 4; int records = 0;
    memset(out, 0, sizeof *out);
    while (i + 2 <= n) {
        uint8_t type = buf[i], len = buf[i + 1];
        i += 2;
        if (i + len > n) return -1;
        switch (type) {
        case 1: if (len != 4) return -1;
                out->counter = (uint32_t)buf[i] << 24 | buf[i+1] << 16 | buf[i+2] << 8 | buf[i+3]; break;
        case 2: out->name_len = len; break;
        case 3: memcpy(out->label, buf + i, len);       /* BUG: len can be up to 255 */
                if (len < sizeof out->label) out->label[len] = 0; break;
        default: return -1;
        }
        i += len; records++;
    }
    return records;
}
