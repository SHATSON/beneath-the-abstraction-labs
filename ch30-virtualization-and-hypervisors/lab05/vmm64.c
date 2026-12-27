/* vmm64.c - run a flat 64-bit guest binary under KVM. The VMM builds what firmware or a boot
 * loader would: identity-mapped page tables (one 2 MB page), and segment and control registers
 * for long mode. The guest prints through port 0x3f8; the VMM reports its final registers.
 * Build: gcc -O2 -Wall -o vmm64 vmm64.c          Run: ./vmm64 guest64.bin */
#include <err.h>
#include <fcntl.h>
#include <linux/kvm.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define MEM_SIZE   0x200000        /* 2 MB of guest RAM */
#define PML4_ADDR  0x1000          /* page tables live in the first pages */
#define PDPT_ADDR  0x2000
#define PD_ADDR    0x3000
#define CODE_ADDR  0x100000        /* the guest binary is loaded at 1 MB */

/* Page-table entry bits */
#define PTE_P  (1ULL << 0)         /* present */
#define PTE_RW (1ULL << 1)         /* writable */
#define PTE_PS (1ULL << 7)         /* in a PD entry: this maps a 2 MB page */

/* Control-register bits */
#define CR0_PE (1U << 0)
#define CR0_PG (1U << 31)
#define CR4_PAE (1U << 5)
#define EFER_LME (1U << 8)         /* long mode enable */
#define EFER_LMA (1U << 10)        /* long mode active */

int main(int argc, char **argv) {
    if (argc < 2) errx(2, "usage: vmm64 GUEST.bin");
    setvbuf(stdout, NULL, _IONBF, 0);
    int kvm = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (kvm < 0) err(1, "/dev/kvm");
    int vm = ioctl(kvm, KVM_CREATE_VM, 0);
    uint8_t *mem = mmap(NULL, MEM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    struct kvm_userspace_memory_region region = {
        .slot = 0, .guest_phys_addr = 0, .memory_size = MEM_SIZE, .userspace_addr = (uintptr_t)mem};
    if (ioctl(vm, KVM_SET_USER_MEMORY_REGION, &region) < 0) err(1, "KVM_SET_USER_MEMORY_REGION");

    /* Load the guest binary. */
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) err(1, "%s", argv[1]);
    ssize_t n = read(fd, mem + CODE_ADDR, MEM_SIZE - CODE_ADDR);
    close(fd);
    printf("loaded %zd bytes at 0x%x\n", n, CODE_ADDR);

    /* Four-level paging, identity map of the first 2 MB: PML4[0] -> PDPT[0] -> PD[0] = 2 MB page. */
    uint64_t *pml4 = (void *)(mem + PML4_ADDR), *pdpt = (void *)(mem + PDPT_ADDR), *pd = (void *)(mem + PD_ADDR);
    pml4[0] = PDPT_ADDR | PTE_P | PTE_RW;
    pdpt[0] = PD_ADDR | PTE_P | PTE_RW;
    pd[0] = 0 | PTE_P | PTE_RW | PTE_PS;
    if (getenv("NO_PD")) pd[0] = 0;   /* experiment: remove the mapping the code runs in */

    int vcpu = ioctl(vm, KVM_CREATE_VCPU, 0);
    struct kvm_run *run = mmap(NULL, ioctl(kvm, KVM_GET_VCPU_MMAP_SIZE, 0), PROT_READ | PROT_WRITE,
                               MAP_SHARED, vcpu, 0);

    /* Tell KVM which CPU features the guest has. Without this, the guest CPU "lacks" long
     * mode, and KVM rejects EFER.LME with EINVAL. We give it everything KVM supports. */
    struct { struct kvm_cpuid2 c; struct kvm_cpuid_entry2 e[128]; } cpuid = {.c.nent = 128};
    if (ioctl(kvm, KVM_GET_SUPPORTED_CPUID, &cpuid) < 0) err(1, "KVM_GET_SUPPORTED_CPUID");
    if (ioctl(vcpu, KVM_SET_CPUID2, &cpuid) < 0) err(1, "KVM_SET_CPUID2");

    /* Long mode needs CR0.PE+PG, CR4.PAE, EFER.LME+LMA, CR3 = PML4, and a 64-bit code segment
     * (L=1). KVM takes the segment registers directly, so no GDT is needed in guest memory
     * as long as the guest doesn't reload a segment register. */
    struct kvm_sregs s;
    ioctl(vcpu, KVM_GET_SREGS, &s);
    s.cr3 = PML4_ADDR;
    s.cr4 = CR4_PAE;
    s.cr0 = CR0_PE | CR0_PG;
    s.efer = EFER_LME | EFER_LMA;
    struct kvm_segment code = {.base = 0, .limit = 0xffffffff, .selector = 0x8, .type = 11 /* exec/read, accessed */,
                               .present = 1, .dpl = 0, .db = 0, .s = 1, .l = 1, .g = 1};
    struct kvm_segment data = code;
    data.type = 3; /* read/write, accessed */
    data.selector = 0x10; data.l = 0; data.db = 1;
    s.cs = code;
    s.ds = s.es = s.fs = s.gs = s.ss = data;
    if (ioctl(vcpu, KVM_SET_SREGS, &s) < 0) err(1, "KVM_SET_SREGS");
    struct kvm_regs r = {.rip = CODE_ADDR, .rsp = MEM_SIZE, .rflags = 0x2};
    if (ioctl(vcpu, KVM_SET_REGS, &r) < 0) err(1, "KVM_SET_REGS");

    long io_exits = 0;
    for (;;) {
        if (ioctl(vcpu, KVM_RUN, 0) < 0) err(1, "KVM_RUN");
        if (run->exit_reason == KVM_EXIT_IO && run->io.port == 0x3f8 && run->io.direction == KVM_EXIT_IO_OUT) {
            putchar(*((char *)run + run->io.data_offset));
            io_exits++;
        } else if (run->exit_reason == KVM_EXIT_HLT) {
            ioctl(vcpu, KVM_GET_REGS, &r);
            ioctl(vcpu, KVM_GET_SREGS, &s);
            printf("KVM_EXIT_HLT after %ld I/O exits\n", io_exits);
            printf("RAX = %llu (20!)\nRBX = 0x%llx (CR3)\nRCX = 0x%llx (CR4)\nRIP = 0x%llx, EFER = 0x%llx\n",
                   r.rax, r.rbx, r.rcx, r.rip, s.efer);
            return 0;
        } else if (run->exit_reason == KVM_EXIT_SHUTDOWN) {
            errx(1, "KVM_EXIT_SHUTDOWN: the guest triple-faulted (bad page tables or segments?)");
        } else
            errx(1, "unexpected exit %d", run->exit_reason);
    }
}
