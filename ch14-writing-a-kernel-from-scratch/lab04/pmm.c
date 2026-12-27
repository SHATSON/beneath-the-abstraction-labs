/* pmm.c - physical memory manager: one bit per 4 KiB frame */
#include "kernel.h"
#include "limine.h"
#include "spinlock.h"

extern volatile struct limine_memmap_request memmap_request;
extern volatile struct limine_hhdm_request hhdm_request;

uint64_t hhdm;                          /* virtual = physical + hhdm, for all RAM */
static uint8_t *bitmap;                 /* bit set = frame in use */
static uint64_t nframes, free_frames, next_hint;
static spinlock_t pmm_lock;

static const char *type_names[] = { "usable", "reserved", "ACPI reclaimable", "ACPI NVS",
    "bad memory", "bootloader reclaimable", "kernel and modules", "framebuffer" };

static void set_used(uint64_t f) { bitmap[f / 8] |= 1 << (f % 8); }
static void set_free(uint64_t f) { bitmap[f / 8] &= ~(1 << (f % 8)); }
static bool is_used(uint64_t f) { return bitmap[f / 8] & (1 << (f % 8)); }

void pmm_init(void)
{
    hhdm = hhdm_request.response->offset;
    struct limine_memmap_response *mm = memmap_request.response;
    uint64_t top = 0, usable = 0;

    kprintf("memory map (%lu entries):\n", mm->entry_count);
    for (uint64_t i = 0; i < mm->entry_count; i++) {
        struct limine_memmap_entry *e = mm->entries[i];
        kprintf("  %016lx-%016lx %8lu KiB  %s\n", e->base, e->base + e->length - 1, e->length / 1024,
                e->type < 8 ? type_names[e->type] : "?");
        if (e->type == LIMINE_MEMMAP_USABLE) {
            usable += e->length;
            if (e->base + e->length > top) top = e->base + e->length;
        }
    }
    nframes = top / PAGE_SIZE;
    uint64_t bitmap_bytes = ALIGN_UP(nframes / 8 + 1, PAGE_SIZE);

    /* Put the bitmap in the first usable region big enough to hold it. */
    for (uint64_t i = 0; i < mm->entry_count; i++) {
        struct limine_memmap_entry *e = mm->entries[i];
        if (e->type == LIMINE_MEMMAP_USABLE && e->length >= bitmap_bytes) {
            bitmap = (uint8_t *)(e->base + hhdm);
            break;
        }
    }
    memset(bitmap, 0xff, bitmap_bytes);                /* everything used... */
    for (uint64_t i = 0; i < mm->entry_count; i++) {   /* ...except usable RAM */
        struct limine_memmap_entry *e = mm->entries[i];
        if (e->type != LIMINE_MEMMAP_USABLE) continue;
        for (uint64_t a = e->base; a < e->base + e->length; a += PAGE_SIZE) { set_free(a / PAGE_SIZE); free_frames++; }
    }
    uint64_t bm_phys = (uint64_t)bitmap - hhdm;        /* ...and the bitmap itself is used */
    for (uint64_t a = bm_phys; a < bm_phys + bitmap_bytes; a += PAGE_SIZE) { set_used(a / PAGE_SIZE); free_frames--; }
    if (!is_used(0)) { set_used(0); free_frames--; }   /* never hand out physical page 0 */
    kprintf("pmm: %lu MiB usable, %lu frames tracked, bitmap %lu bytes at phys %lx, %lu frames free\n",
            usable >> 20, nframes, bitmap_bytes, bm_phys, free_frames);
}

uint64_t pmm_alloc(void)                /* returns a physical address, or 0 */
{
    spin_lock(&pmm_lock);
    for (uint64_t n = 0; n < nframes; n++) {
        uint64_t f = (next_hint + n) % nframes;
        if (!is_used(f)) {
            set_used(f); free_frames--; next_hint = f + 1;
            spin_unlock(&pmm_lock);
            memset((void *)(f * PAGE_SIZE + hhdm), 0, PAGE_SIZE);
            return f * PAGE_SIZE;
        }
    }
    spin_unlock(&pmm_lock);
    return 0;
}

void pmm_free(uint64_t phys)
{
    uint64_t f = phys / PAGE_SIZE;
    spin_lock(&pmm_lock);
    if (phys % PAGE_SIZE || f >= nframes || !is_used(f)) {
        spin_unlock(&pmm_lock);
        panic("pmm_free: bad or double free of %lx", phys);
    }
    set_free(f); free_frames++;
    if (f < next_hint) next_hint = f;
    spin_unlock(&pmm_lock);
}

uint64_t pmm_free_count(void) { return free_frames; }
