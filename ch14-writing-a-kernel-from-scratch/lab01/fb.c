/* fb.c - a text console drawn pixel by pixel on the boot loader's framebuffer */
#include "kernel.h"
#include "limine.h"

extern volatile struct limine_framebuffer_request fb_request;
extern const uint8_t _binary_src_font_psf_start[];   /* the PSF font, linked in by objcopy */

static uint32_t *fb;
static uint64_t width, height, pitch;                 /* pitch is in bytes */
static int cols, rows, cx, cy;
static const uint8_t *glyphs;
static int glyph_h;
static uint32_t fg = 0xd0d0d0, bg = 0x101828;

void fb_init(void)
{
    if (!fb_request.response || fb_request.response->framebuffer_count < 1) return;
    struct limine_framebuffer *f = fb_request.response->framebuffers[0];
    if (f->bpp != 32) return;
    fb = f->address; width = f->width; height = f->height; pitch = f->pitch;
    /* PSF1 header: magic 0x36 0x04, mode, bytes per glyph (= height, 8 pixels wide) */
    const uint8_t *psf = _binary_src_font_psf_start;
    if (psf[0] != 0x36 || psf[1] != 0x04) { fb = NULL; return; }
    glyph_h = psf[3];
    glyphs = psf + 4;
    cols = width / 8; rows = height / glyph_h;
    for (uint64_t y = 0; y < height; y++)
        for (uint64_t x = 0; x < width; x++) fb[y * (pitch / 4) + x] = bg;
}

static void draw_glyph(int c, int col, int row)
{
    const uint8_t *g = glyphs + (unsigned char)c * glyph_h;
    for (int y = 0; y < glyph_h; y++) {
        uint32_t *line = fb + (row * glyph_h + y) * (pitch / 4) + col * 8;
        for (int x = 0; x < 8; x++) line[x] = (g[y] & (0x80 >> x)) ? fg : bg;
    }
}

static void scroll(void)
{
    uint64_t line_bytes = pitch * glyph_h;
    memmove(fb, (uint8_t *)fb + line_bytes, line_bytes * (rows - 1));
    for (uint64_t i = 0; i < line_bytes / 4; i++) ((uint32_t *)((uint8_t *)fb + line_bytes * (rows - 1)))[i] = bg;
    cy = rows - 1;
}

void fb_putc(char c)
{
    if (!fb) return;
    if (c == '\n') { cx = 0; if (++cy == rows) scroll(); return; }
    if (c == '\r') { cx = 0; return; }
    if (c == '\b') { if (cx > 0) { cx--; draw_glyph(' ', cx, cy); } return; }
    draw_glyph(c, cx, cy);
    if (++cx == cols) { cx = 0; if (++cy == rows) scroll(); }
}
