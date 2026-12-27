/* initrd.c - the ramdisk: a ustar archive the boot loader loaded as a module */
#include "kernel.h"
#include "limine.h"

extern volatile struct limine_module_request module_request;

static const uint8_t *tar;
static uint64_t tar_size;

static uint64_t octal(const char *s, int n)
{
    uint64_t v = 0;
    for (int i = 0; i < n && s[i] >= '0' && s[i] <= '7'; i++) v = v * 8 + (s[i] - '0');
    return v;
}

void initrd_init(void)
{
    struct limine_module_response *m = module_request.response;
    if (!m || m->module_count < 1) panic("no initrd module");
    tar = m->modules[0]->address;
    tar_size = m->modules[0]->size;
    kprintf("initrd: %s, %lu bytes at %p\n", m->modules[0]->path, tar_size, tar);
}

/* Visit each regular file: name (without a leading "./"), contents, size. Header blocks are
 * 512 bytes: name at 0, size (octal text) at 124, type at 156, "ustar" at 257. */
void initrd_foreach(void (*fn)(const char *name, const void *data, uint64_t size, bool dir))
{
    for (uint64_t off = 0; off + 512 <= tar_size; ) {
        const char *h = (const char *)tar + off;
        if (!h[0]) break;                                   /* two zero blocks end the archive */
        if (memcmp(h + 257, "ustar", 5)) panic("initrd: bad tar header at %lu", off);
        uint64_t size = octal(h + 124, 12);
        char type = h[156];
        if (type == '0' || type == 0 || type == '5') fn(h, h + 512, size, type == '5');
        off += 512 + ALIGN_UP(size, 512);
    }
}

static const char *find_name; static const void *found; static uint64_t found_size;
static void match(const char *name, const void *data, uint64_t size, bool dir)
{
    if (!dir && !strcmp(name, find_name)) { found = data; found_size = size; }
}

const void *initrd_find(const char *path, uint64_t *size)   /* path like "/bin/hello" */
{
    find_name = path[0] == '/' ? path + 1 : path;
    found = NULL;
    initrd_foreach(match);
    if (found) *size = found_size;
    return found;
}
