/* main.c - kernel entry point and the demonstrations from each lab */
#include "arch.h"
#include "io.h"
#include "kernel.h"
#include "limine.h"
#include "process.h"
#include "sched.h"
#include "vmm.h"

/* Requests the boot loader reads from our ELF file before it starts us. */
#define REQ __attribute__((used, section(".limine_requests")))
__attribute__((used, section(".limine_requests_start"))) static volatile LIMINE_REQUESTS_START_MARKER;
REQ static volatile LIMINE_BASE_REVISION(3);
REQ volatile struct limine_framebuffer_request fb_request = { .id = LIMINE_FRAMEBUFFER_REQUEST };
REQ volatile struct limine_memmap_request memmap_request = { .id = LIMINE_MEMMAP_REQUEST };
REQ volatile struct limine_hhdm_request hhdm_request = { .id = LIMINE_HHDM_REQUEST };
REQ volatile struct limine_bootloader_info_request info_request = { .id = LIMINE_BOOTLOADER_INFO_REQUEST };
REQ volatile struct limine_executable_cmdline_request cmdline_request = { .id = LIMINE_EXECUTABLE_CMDLINE_REQUEST };
REQ volatile struct limine_executable_address_request kaddr_request = { .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST };
REQ volatile struct limine_module_request module_request = { .id = LIMINE_MODULE_REQUEST };
REQ volatile struct limine_mp_request mp_request = { .id = LIMINE_MP_REQUEST };
__attribute__((used, section(".limine_requests_end"))) static volatile LIMINE_REQUESTS_END_MARKER;

static const char *cmdline = "";
static bool arg(const char *s)                 /* is s one of the space-separated words? */
{
    size_t n = strlen(s);
    for (const char *p = cmdline; *p; ) {
        if (!strncmp(p, s, n) && (p[n] == ' ' || !p[n])) return true;
        while (*p && *p != ' ') p++;
        while (*p == ' ') p++;
    }
    return false;
}

/* ... breakpoint, poke, lab2_tests, lab4_demo ... lab8_demo: see Labs 2-8 ... */

int64_t do_spawn(const char *path, int argc, char args[][64], struct process *parent);

void kmain(void)
{
    serial_init();
    if (!LIMINE_BASE_REVISION_SUPPORTED) { kprintf("boot loader too old\n"); halt_forever(); }
    fb_init();
    if (cmdline_request.response) cmdline = cmdline_request.response->cmdline;
    bool verbose = arg("verbose");
    if (!verbose) debug_proc = false;

    struct limine_framebuffer *f = fb_request.response->framebuffers[0];
    kprintf("Beneath the Abstraction kernel\n");
    kprintf("booted by %s %s, command line \"%s\"\n", info_request.response->name, info_request.response->version, cmdline);
    if (verbose) kprintf("framebuffer: %lux%lu, %u bpp; direct map at %lx\n", f->width, f->height, f->bpp, hhdm_request.response->offset);

    gdt_init();                                         /* Lab 2 */
    idt_init();
    irq_register(3, breakpoint);
    lab2_tests();
    pic_init();                                         /* Lab 3 */
    timer_init();
    input_init();
    sti();
    pmm_init();                                         /* Lab 4 */
    if (arg("demo=4")) lab4_demo();
    vmm_init();                                         /* Lab 5 */
    if (arg("demo=5")) lab5_demo();
    if (arg("demo=6")) lab6_demo();                     /* Lab 6 */
    sched_init();                                       /* Lab 7 */
    if (arg("demo=7")) lab7_demo();
    syscall_init();                                     /* Lab 8 */
    if (arg("demo=8")) lab8_demo();
    initrd_init();                                      /* Lab 9 */
    vfs_init();                                         /* Lab 10 */
    smp_init();                                         /* Lab 11 */

    const char *first = arg("demo=9") ? "/bin/spawner" : arg("demo=10") ? "/bin/filetest" : "/bin/sh";
    char args[1][64];
    strncpy0(args[0], first, 64);
    int64_t pid = do_spawn(first, 1, args, NULL);
    if (pid < 0) panic("cannot start %s: error %ld", first, pid);
    for (;;) {                                          /* kmain watches the first process and restarts it */
        struct process *p = process_find((int)pid);
        if (p && p->exited) {
            kprintf("[kernel] %s exited with status %d; %lu frames free, ",
                    first, p->exit_status, pmm_free_count());
            heap_stats();
            if (arg("demo=9") || arg("demo=10") || arg("demo=11")) { kprintf("halting\n"); halt_forever(); }
            pid = do_spawn(first, 1, args, NULL);       /* respawn the shell */
        }
        thread_sleep(100);
    }
}
