/* vmm16.c - the smallest useful virtual machine monitor: run a few bytes of 16-bit real-mode
 * guest code under KVM and handle its I/O port writes, so the guest can print.
 * Build: gcc -O2 -Wall -o vmm16 vmm16.c        Run: ./vmm16   (needs /dev/kvm) */
#include <err.h>
#include <fcntl.h>
#include <linux/kvm.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void) {
    /* Guest code, real mode, loaded at guest physical address 0x1000:
     *   mov dx, 0x3f8 ; add al, bl ; add al, '0' ; out dx, al ; mov al, 10 ; out dx, al ; hlt */
    const uint8_t code[] = {0xba, 0xf8, 0x03, 0x00, 0xd8, 0x04, '0', 0xee,
                            0xb0, '\n', 0xee, 0xf4};

    setvbuf(stdout, NULL, _IONBF, 0);
    int kvm = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (kvm < 0) err(1, "/dev/kvm");
    printf("KVM API version %d\n", ioctl(kvm, KVM_GET_API_VERSION, 0));
    int vm = ioctl(kvm, KVM_CREATE_VM, 0);
    if (vm < 0) err(1, "KVM_CREATE_VM");

    /* One page of guest RAM, backed by ordinary anonymous memory in this process. */
    uint8_t *mem = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    memcpy(mem, code, sizeof code);
    struct kvm_userspace_memory_region region = {
        .slot = 0, .guest_phys_addr = 0x1000, .memory_size = 0x1000, .userspace_addr = (uintptr_t)mem};
    if (ioctl(vm, KVM_SET_USER_MEMORY_REGION, &region) < 0) err(1, "KVM_SET_USER_MEMORY_REGION");

    int vcpu = ioctl(vm, KVM_CREATE_VCPU, 0);
    if (vcpu < 0) err(1, "KVM_CREATE_VCPU");
    int runsz = ioctl(kvm, KVM_GET_VCPU_MMAP_SIZE, 0);
    struct kvm_run *run = mmap(NULL, runsz, PROT_READ | PROT_WRITE, MAP_SHARED, vcpu, 0);

    /* Registers: CS base 0 so that IP 0x1000 is physical 0x1000; AL = 2, BL = 3. */
    struct kvm_sregs sregs;
    ioctl(vcpu, KVM_GET_SREGS, &sregs);
    sregs.cs.base = 0; sregs.cs.selector = 0;
    ioctl(vcpu, KVM_SET_SREGS, &sregs);
    struct kvm_regs regs = {.rip = 0x1000, .rax = 2, .rbx = 3, .rflags = 0x2};
    ioctl(vcpu, KVM_SET_REGS, &regs);

    for (int exits = 1;; exits++) {
        if (ioctl(vcpu, KVM_RUN, 0) < 0) err(1, "KVM_RUN");
        switch (run->exit_reason) {
        case KVM_EXIT_HLT:
            printf("exit %d: KVM_EXIT_HLT, guest halted\n", exits);
            return 0;
        case KVM_EXIT_IO:
            if (run->io.direction == KVM_EXIT_IO_OUT && run->io.port == 0x3f8 && run->io.size == 1) {
                char c = *((char *)run + run->io.data_offset);
                printf("exit %d: KVM_EXIT_IO, out 0x3f8 <- 0x%02x %s\n", exits, (uint8_t)c,
                       c == '\n' ? "'\\n'" : (char[]){'\'', c, '\'', 0});
            } else
                printf("exit %d: unhandled I/O, port 0x%x\n", exits, run->io.port);
            break;
        default:
            errx(1, "exit %d: unexpected exit reason %d", exits, run->exit_reason);
        }
    }
}
