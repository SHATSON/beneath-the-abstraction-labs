/* pkt.c - parse a checksummed packet (Lab 6).
 * Format: "PKT1" | len (2 bytes, big-endian) | payload (len bytes) | crc32(payload) (4 bytes, big-endian)
 * The payload is a list of records: [tag:1][n:1][n bytes]. Tag 7 is a "route" record that names
 * a list of hops, one byte each; they are copied into a fixed array of 8. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

uint32_t crc32(const uint8_t *p, size_t n) {
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xedb88320u & -(c & 1));
    }
    return ~c;
}

unsigned route_sum;                                         /* results must be used, or -O1 deletes them */

static int parse_payload(const uint8_t *p, size_t n) {
    uint8_t hops[8]; int records = 0;
    for (size_t i = 0; i + 2 <= n; ) {
        uint8_t tag = p[i], len = p[i + 1];
        if (i + 2 + len > n) return -1;
        if (tag == 7) {
            if (len > 0 && p[i + 2] == 0xA5) {             /* route records start with a marker byte */
                memcpy(hops, p + i + 3, len - 1);           /* BUG: no check that len - 1 <= 8 */
                for (int k = 0; k < len - 1 && k < 8; k++) route_sum += hops[k];
            }
        }
        i += 2 + len; records++;
    }
    return records;
}

int parse_packet(const uint8_t *buf, size_t n) {
    if (n < 10 || memcmp(buf, "PKT1", 4) != 0) return -1;
    size_t len = (size_t)buf[4] << 8 | buf[5];
    if (6 + len + 4 != n) return -1;
    const uint8_t *c = buf + 6 + len;
    uint32_t want = (uint32_t)c[0] << 24 | c[1] << 16 | c[2] << 8 | c[3];
    if (crc32(buf + 6, len) != want) return -1;              /* corrupted packets are dropped */
    return parse_payload(buf + 6, len);
}
