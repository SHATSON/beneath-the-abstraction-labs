/* pngwalk.c - list the chunks of a PNG file and verify every CRC.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o pngwalk pngwalk.c
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t crc_table[256];

/* Standard CRC-32 (polynomial 0xEDB88320, reflected), as used by PNG and zlib. */
static void crc_init(void)
{
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++)
            c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_table[n] = c;
    }
}

static uint32_t crc_update(uint32_t crc, const uint8_t *buf, size_t len)
{
    for (size_t i = 0; i < len; i++)
        crc = crc_table[(crc ^ buf[i]) & 0xFF] ^ (crc >> 8);
    return crc;
}

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: %s file.png\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }

    static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    uint8_t hdr[8];
    if (fread(hdr, 1, 8, f) != 8 || memcmp(hdr, sig, 8) != 0) {
        fprintf(stderr, "not a PNG (bad signature)\n");
        return 1;
    }
    crc_init();

    int bad = 0;
    for (;;) {
        uint8_t lt[8];                               /* length + type */
        if (fread(lt, 1, 8, f) != 8) { fprintf(stderr, "truncated file\n"); return 1; }
        uint32_t len = be32(lt);
        if (len > 0x7FFFFFFFu) { fprintf(stderr, "chunk too large\n"); return 1; }
        uint8_t *data = malloc(len ? len : 1);
        uint8_t crcbuf[4];
        if (!data || fread(data, 1, len, f) != len || fread(crcbuf, 1, 4, f) != 4) {
            fprintf(stderr, "truncated chunk\n");
            return 1;
        }
        uint32_t crc = crc_update(0xFFFFFFFFu, lt + 4, 4);
        crc = crc_update(crc, data, len) ^ 0xFFFFFFFFu;
        int ok = crc == be32(crcbuf);
        bad |= !ok;

        printf("%.4s  length %-6" PRIu32 " crc %08" PRIX32 " %s", (char *)lt + 4, len,
               be32(crcbuf), ok ? "ok" : "MISMATCH");
        if (memcmp(lt + 4, "IHDR", 4) == 0 && len == 13)
            printf("  (%" PRIu32 " x %" PRIu32 ", depth %u, colour type %u)",
                   be32(data), be32(data + 4), data[8], data[9]);
        putchar('\n');

        int end = memcmp(lt + 4, "IEND", 4) == 0;
        free(data);
        if (end) break;
    }
    fclose(f);
    return bad;
}
