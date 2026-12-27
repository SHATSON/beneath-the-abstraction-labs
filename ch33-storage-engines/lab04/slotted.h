/* slotted.h - a slotted page for variable-length records, 4096 bytes:
 *
 *   [ header 8 B | slot 0 | slot 1 | ... -> free space <- ... | record 1 | record 0 ]
 *
 * Slots grow up from the header, records grow down from the end. A record is named by its
 * slot number, which never changes while the record lives, so other pages can point at
 * (page, slot) even when compaction moves the bytes. */
#include <stdint.h>
#include <string.h>

#define PAGE 4096
typedef struct { uint16_t nslots, free_lo, free_hi, garbage; } Header;   /* free space = [free_lo, free_hi) */
typedef struct { uint16_t off, len; } Slot;                            /* len 0 = empty slot */
#define HDR(p) ((Header *)(p))
#define SLOT(p, i) ((Slot *)((p) + sizeof(Header)) + (i))

static void sp_init(uint8_t *p) { memset(p, 0, PAGE); *HDR(p) = (Header){0, sizeof(Header), PAGE, 0}; }
static int sp_free(uint8_t *p) { return HDR(p)->free_hi - HDR(p)->free_lo; }       /* contiguous free bytes */

static void sp_compact(uint8_t *p) {        /* slide live records to the end; slots keep their numbers */
    uint8_t tmp[PAGE]; uint16_t hi = PAGE;
    for (int i = 0; i < HDR(p)->nslots; i++) {
        Slot *s = SLOT(p, i);
        if (!s->len) continue;
        hi -= s->len; memcpy(tmp + hi, p + s->off, s->len); s->off = hi;
    }
    memcpy(p + hi, tmp + hi, PAGE - hi);
    HDR(p)->free_hi = hi; HDR(p)->garbage = 0;
}

static int sp_insert(uint8_t *p, const void *rec, uint16_t len) {   /* returns slot number, or -1 if full */
    Header *h = HDR(p); int slot = -1;
    for (int i = 0; i < h->nslots; i++) if (!SLOT(p, i)->len) { slot = i; break; }   /* reuse an empty slot */
    int need = len + (slot < 0 ? (int)sizeof(Slot) : 0);
    if (need > sp_free(p) + h->garbage) return -1;           /* doesn't fit even after compaction */
    if (need > sp_free(p)) sp_compact(p);                     /* fits only after compaction */
    if (slot < 0) { slot = h->nslots++; h->free_lo += sizeof(Slot); }
    h->free_hi -= len; memcpy(p + h->free_hi, rec, len);
    *SLOT(p, slot) = (Slot){h->free_hi, len};
    return slot;
}

static int sp_get(uint8_t *p, int slot, const uint8_t **rec) {
    if (slot >= HDR(p)->nslots || !SLOT(p, slot)->len) return -1;
    *rec = p + SLOT(p, slot)->off; return SLOT(p, slot)->len;
}

static void sp_delete(uint8_t *p, int slot) {   /* the bytes become garbage until the next compaction */
    Slot *s = SLOT(p, slot); HDR(p)->garbage += s->len; s->len = 0;
    while (HDR(p)->nslots && !SLOT(p, HDR(p)->nslots - 1)->len) { HDR(p)->nslots--; HDR(p)->free_lo -= sizeof(Slot); }
}

static int sp_update(uint8_t *p, int slot, const void *rec, uint16_t len) {   /* same slot number, or -1 */
    Slot *s = SLOT(p, slot);
    if (len <= s->len) { memcpy(p + s->off, rec, len); HDR(p)->garbage += s->len - len; s->len = len; return slot; }
    if (len > sp_free(p) + HDR(p)->garbage + s->len) return -1;
    HDR(p)->garbage += s->len; s->len = 0;                    /* free the old bytes, then place the new ones */
    if (len > sp_free(p)) sp_compact(p);
    HDR(p)->free_hi -= len; memcpy(p + HDR(p)->free_hi, rec, len); *s = (Slot){HDR(p)->free_hi, len};
    return slot;
}
