/* minivmm.c - a virtual machine monitor that boots Linux. It loads a bzImage and an initramfs
 * following the x86 boot protocol, starts the kernel at its 32-bit entry point, and emulates
 * two devices: a 16550 UART on ports 0x3f8-0x3ff (IRQ 4) and a virtio-mmio console at
 * 0xd0000000 (IRQ 5). Interrupt controllers and the timer are KVM's in-kernel models.
 * Build: gcc -O2 -Wall -o minivmm minivmm.c
 * Usage: minivmm BZIMAGE INITRD "KERNEL COMMAND LINE"     (exits when the guest reboots) */
#include <err.h>
#include <fcntl.h>
#include <linux/kvm.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MEM_SIZE    (256u << 20)
#define BOOT_PARAMS 0x10000        /* the "zero page" */
#define CMDLINE     0x20000
#define KERNEL_ADDR 0x100000       /* protected-mode kernel, as the boot protocol requires */
#define INITRD_ADDR 0x8000000      /* 128 MB */
#define VIO_BASE    0xd0000000ULL
#define VIO_IRQ     5
#define UART_IRQ    4

static uint8_t *mem;
static int vm;
static long n_io, n_mmio, n_uart_tx, n_vio_bytes, n_irq;

static void set_irq(int irq, int level) {
    struct kvm_irq_level l = {.irq = irq, .level = level};
    if (ioctl(vm, KVM_IRQ_LINE, &l) < 0) err(1, "KVM_IRQ_LINE");
    if (level) n_irq++;
}

/* ---- 16550 UART: transmit only, with the "transmitter empty" interrupt Linux relies on ---- */
static struct { uint8_t ier, lcr, mcr, scr, dll, dlm; int thre_pending; } uart;

static void uart_update_irq(void) { set_irq(UART_IRQ, (uart.ier & 0x02) && uart.thre_pending); }

static uint8_t uart_in(int reg) {
    int dlab = uart.lcr & 0x80;
    switch (reg) {
    case 0: return dlab ? uart.dll : 0;
    case 1: return dlab ? uart.dlm : uart.ier;
    case 2: if ((uart.ier & 0x02) && uart.thre_pending) {    /* IIR: THR-empty interrupt */
                uart.thre_pending = 0; uart_update_irq(); return 0xc2;
            }
            return 0xc1;                                        /* no interrupt pending */
    case 3: return uart.lcr;
    case 4: return uart.mcr;
    case 5: return 0x60;                                        /* LSR: transmitter empty */
    case 6: return 0xb0;
    default: return uart.scr;
    }
}

static void uart_out(int reg, uint8_t v) {
    int dlab = uart.lcr & 0x80;
    switch (reg) {
    case 0: if (dlab) { uart.dll = v; break; }
            putchar(v); n_uart_tx++;
            uart.thre_pending = 1; uart_update_irq(); break;    /* sent at once: THR empty again */
    case 1: if (dlab) { uart.dlm = v; break; }
            if ((v & 0x02) && !(uart.ier & 0x02)) uart.thre_pending = 1;   /* enabling THRI fires it */
            uart.ier = v & 0x0f; uart_update_irq(); break;
    case 3: uart.lcr = v; break;
    case 4: uart.mcr = v; break;
    case 7: uart.scr = v; break;
    }
}

/* ---- virtio-mmio (version 2) console: device ID 3, queue 0 = receive, queue 1 = transmit ---- */
#define QSIZE 64
struct vq { uint32_t num, ready; uint64_t desc, avail, used; uint16_t last_avail; };
static struct {
    uint32_t status, dfsel, gfsel, qsel, isr;
    uint64_t driver_features;
    struct vq q[2];
} vio;

struct vring_desc { uint64_t addr; uint32_t len; uint16_t flags, next; };

static void *gpa(uint64_t a, uint64_t len) {
    if (a + len > MEM_SIZE) errx(1, "guest address 0x%llx out of range", (unsigned long long)a);
    return mem + a;
}

/* The driver has put buffers on the transmit queue: print them, return them as used. */
static void vio_tx(void) {
    struct vq *q = &vio.q[1];
    if (!q->ready) return;
    volatile uint16_t *avail_idx = gpa(q->avail + 2, 2);
    uint16_t *ring = gpa(q->avail + 4, 2 * q->num);
    volatile uint16_t *used_idx = gpa(q->used + 2, 2);
    struct { uint32_t id, len; } *used = gpa(q->used + 4, 8 * q->num);
    while (q->last_avail != *avail_idx) {
        uint16_t head = ring[q->last_avail % q->num], i = head;
        uint32_t total = 0;
        for (;;) {                                             /* walk the descriptor chain */
            struct vring_desc *d = gpa(q->desc + 16 * i, 16);
            fwrite(gpa(d->addr, d->len), 1, d->len, stdout);
            total += d->len;
            if (!(d->flags & 1)) break;                         /* VIRTQ_DESC_F_NEXT */
            i = d->next;
        }
        n_vio_bytes += total;
        used[*used_idx % q->num].id = head;
        used[*used_idx % q->num].len = 0;                       /* we wrote nothing into it */
        __sync_synchronize();
        (*used_idx)++;
        q->last_avail++;
    }
    fflush(stdout);
    vio.isr |= 1;                                               /* "used buffer" notification */
    set_irq(VIO_IRQ, 1);
}

static uint32_t vio_read(uint64_t off) {
    struct vq *q = &vio.q[vio.qsel & 1];
    switch (off) {
    case 0x000: return 0x74726976;                              /* "virt" */
    case 0x004: return 2;                                       /* version 2 (modern) */
    case 0x008: return 3;                                       /* console */
    case 0x00c: return 0x554d4551;                              /* vendor: "QEMU" (any value works) */
    case 0x010: return vio.dfsel == 1 ? 1 : 0;                  /* only VIRTIO_F_VERSION_1 (bit 32) */
    case 0x034: return vio.qsel < 2 ? QSIZE : 0;                /* QueueNumMax */
    case 0x044: return q->ready;
    case 0x060: return vio.isr;
    case 0x070: return vio.status;
    case 0x0fc: return 0;                                       /* config generation */
    default:    return 0;                                       /* config space: cols/rows = 0 */
    }
}

static void vio_write(uint64_t off, uint32_t v) {
    struct vq *q = &vio.q[vio.qsel & 1];
    switch (off) {
    case 0x014: vio.dfsel = v; break;
    case 0x020: if (vio.gfsel < 2) vio.driver_features |= (uint64_t)v << (32 * vio.gfsel); break;
    case 0x024: vio.gfsel = v; break;
    case 0x030: vio.qsel = v; break;
    case 0x038: q->num = v; break;
    case 0x044: q->ready = v; break;
    case 0x050: if (v == 1) vio_tx(); break;                    /* QueueNotify */
    case 0x064: vio.isr &= ~v; if (!vio.isr) set_irq(VIO_IRQ, 0); break;
    case 0x070: vio.status = v;
                if (v == 0) memset(&vio.q, 0, sizeof vio.q);    /* reset */
                break;
    case 0x080: q->desc = (q->desc & ~0xffffffffULL) | v; break;
    case 0x084: q->desc = (q->desc & 0xffffffffULL) | (uint64_t)v << 32; break;
    case 0x090: q->avail = (q->avail & ~0xffffffffULL) | v; break;
    case 0x094: q->avail = (q->avail & 0xffffffffULL) | (uint64_t)v << 32; break;
    case 0x0a0: q->used = (q->used & ~0xffffffffULL) | v; break;
    case 0x0a4: q->used = (q->used & 0xffffffffULL) | (uint64_t)v << 32; break;
    }
}

/* ---- loading Linux ---- */
static size_t load_file(const char *path, uint64_t at, size_t skip) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) err(1, "%s", path);
    struct stat st;
    fstat(fd, &st);
    size_t n = st.st_size - skip;
    if (at + n > MEM_SIZE) errx(1, "%s doesn't fit", path);
    if (pread(fd, mem + at, n, skip) != (ssize_t)n) err(1, "read %s", path);
    close(fd);
    return n;
}

int main(int argc, char **argv) {
    if (argc < 4) errx(2, "usage: minivmm BZIMAGE INITRD CMDLINE");
    setvbuf(stdout, NULL, _IONBF, 0);
    int kvm = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (kvm < 0) err(1, "/dev/kvm");
    vm = ioctl(kvm, KVM_CREATE_VM, 0);
    if (ioctl(vm, KVM_SET_TSS_ADDR, 0xfffbd000) < 0) err(1, "KVM_SET_TSS_ADDR");
    if (ioctl(vm, KVM_CREATE_IRQCHIP, 0) < 0) err(1, "KVM_CREATE_IRQCHIP");    /* PIC, IOAPIC, LAPIC */
    struct kvm_pit_config pit = {.flags = 0};
    if (ioctl(vm, KVM_CREATE_PIT2, &pit) < 0) err(1, "KVM_CREATE_PIT2");          /* the 8254 timer */

    mem = mmap(NULL, MEM_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    struct kvm_userspace_memory_region region = {
        .slot = 0, .guest_phys_addr = 0, .memory_size = MEM_SIZE, .userspace_addr = (uintptr_t)mem};
    if (ioctl(vm, KVM_SET_USER_MEMORY_REGION, &region) < 0) err(1, "KVM_SET_USER_MEMORY_REGION");

    /* The bzImage starts with the real-mode setup code; the 32-bit kernel follows it. */
    uint8_t hdr[0x1000];
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0 || read(fd, hdr, sizeof hdr) != sizeof hdr) err(1, "%s", argv[1]);
    close(fd);
    if (memcmp(hdr + 0x202, "HdrS", 4)) errx(1, "%s: not a bzImage", argv[1]);
    uint16_t version = *(uint16_t *)(hdr + 0x206);
    int setup_sects = hdr[0x1f1] ? hdr[0x1f1] : 4;
    size_t ksize = load_file(argv[1], KERNEL_ADDR, (setup_sects + 1) * 512);
    size_t isize = load_file(argv[2], INITRD_ADDR, 0);
    printf("minivmm: boot protocol %d.%02d, %d setup sectors, kernel %zu bytes, initrd %zu bytes\n",
           version >> 8, version & 0xff, setup_sects, ksize, isize);

    /* The zero page: a copy of the setup header, plus what the loader must fill in. */
    uint8_t *bp = mem + BOOT_PARAMS;
    int hdr_end = 0x202 + hdr[0x201];                            /* the header's own length byte */
    memcpy(bp + 0x1f1, hdr + 0x1f1, hdr_end - 0x1f1);
    bp[0x210] = 0xff;                                            /* type_of_loader: undefined */
    bp[0x211] |= 0x01 | 0x80;                                    /* LOADED_HIGH | CAN_USE_HEAP */
    *(uint16_t *)(bp + 0x224) = 0xfe00;                          /* heap_end_ptr */
    *(uint32_t *)(bp + 0x228) = CMDLINE;                         /* cmd_line_ptr */
    *(uint32_t *)(bp + 0x218) = INITRD_ADDR;                     /* ramdisk_image */
    *(uint32_t *)(bp + 0x21c) = isize;                           /* ramdisk_size */
    *(uint16_t *)(bp + 0x1fa) = 0xffff;                          /* vid_mode: normal */
    strncpy((char *)mem + CMDLINE, argv[3], 4095);
    /* The memory map (e820): low RAM below the legacy hole, and everything above 1 MB. */
    struct e820 { uint64_t addr, size; uint32_t type; } __attribute__((packed)) *e = (void *)(bp + 0x2d0);
    e[0] = (struct e820){0, 0x9fc00, 1};
    e[1] = (struct e820){0x100000, MEM_SIZE - 0x100000, 1};
    bp[0x1e8] = 2;                                               /* e820_entries */

    int vcpu = ioctl(vm, KVM_CREATE_VCPU, 0);
    struct kvm_run *run = mmap(NULL, ioctl(kvm, KVM_GET_VCPU_MMAP_SIZE, 0), PROT_READ | PROT_WRITE,
                               MAP_SHARED, vcpu, 0);
    struct { struct kvm_cpuid2 c; struct kvm_cpuid_entry2 e[128]; } cpuid = {.c.nent = 128};
    if (ioctl(kvm, KVM_GET_SUPPORTED_CPUID, &cpuid) < 0) err(1, "KVM_GET_SUPPORTED_CPUID");
    if (ioctl(vcpu, KVM_SET_CPUID2, &cpuid) < 0) err(1, "KVM_SET_CPUID2");

    /* 32-bit boot protocol: protected mode, paging off, flat 4 GB segments, ESI = zero page. */
    struct kvm_sregs s;
    ioctl(vcpu, KVM_GET_SREGS, &s);
    struct kvm_segment seg = {.base = 0, .limit = 0xffffffff, .present = 1, .s = 1, .db = 1, .g = 1};
    s.cs = seg; s.cs.type = 11; s.cs.selector = 0x10;
    s.ds = s.es = s.fs = s.gs = s.ss = seg;
    s.ds.type = s.es.type = s.fs.type = s.gs.type = s.ss.type = 3;
    s.ds.selector = s.es.selector = s.fs.selector = s.gs.selector = s.ss.selector = 0x18;
    s.cr0 |= 1;                                                  /* PE */
    ioctl(vcpu, KVM_SET_SREGS, &s);
    struct kvm_regs r = {.rip = KERNEL_ADDR, .rsi = BOOT_PARAMS, .rflags = 0x2};
    ioctl(vcpu, KVM_SET_REGS, &r);

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (;;) {
        if (ioctl(vcpu, KVM_RUN, 0) < 0) err(1, "KVM_RUN");
        switch (run->exit_reason) {
        case KVM_EXIT_IO: {
            n_io++;
            uint8_t *d = (uint8_t *)run + run->io.data_offset;
            int p = run->io.port;
            for (unsigned i = 0; i < run->io.count; i++, d += run->io.size) {
                if (p >= 0x3f8 && p <= 0x3ff) {
                    if (run->io.direction == KVM_EXIT_IO_OUT) uart_out(p - 0x3f8, *d);
                    else *d = uart_in(p - 0x3f8);
                } else if (run->io.direction == KVM_EXIT_IO_IN)
                    memset(d, 0xff, run->io.size);              /* nothing here: floating bus */
            }
            break;
        }
        case KVM_EXIT_MMIO: {
            n_mmio++;
            uint64_t a = run->mmio.phys_addr;
            if (a >= VIO_BASE && a < VIO_BASE + 0x1000) {
                uint32_t v = 0;
                if (run->mmio.is_write) { memcpy(&v, run->mmio.data, run->mmio.len); vio_write(a - VIO_BASE, v); }
                else { v = vio_read(a - VIO_BASE); memcpy(run->mmio.data, &v, run->mmio.len); }
            } else if (!run->mmio.is_write)
                memset(run->mmio.data, 0xff, run->mmio.len);
            break;
        }
        case KVM_EXIT_SHUTDOWN:
        case KVM_EXIT_HLT:
            clock_gettime(CLOCK_MONOTONIC, &t1);
            fprintf(stderr, "\nminivmm: guest %s after %.1f s: %ld I/O exits (%ld UART bytes), %ld MMIO exits "
                    "(%ld bytes via virtio-console), %ld interrupts raised\n",
                    run->exit_reason == KVM_EXIT_SHUTDOWN ? "reset (KVM_EXIT_SHUTDOWN)" : "halted",
                    (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9, n_io, n_uart_tx, n_mmio,
                    n_vio_bytes, n_irq);
            return 0;
        case KVM_EXIT_INTERNAL_ERROR:
            errx(1, "KVM_EXIT_INTERNAL_ERROR, suberror %u", run->internal.suberror);
        default:
            errx(1, "unexpected exit %d", run->exit_reason);
        }
    }
}
