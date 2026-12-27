/* syscall.c - the system call table, entered through int 0x80 */
#include "arch.h"
#include "kernel.h"
#include "process.h"

#define EFAULT 14
#define EBADF   9
#define ENOSYS 38

enum { SYS_EXIT, SYS_WRITE, SYS_READ, SYS_GETPID, SYS_SLEEP, SYS_SPAWN, SYS_WAIT,
       SYS_OPEN, SYS_CLOSE, SYS_SBRK, SYS_READDIR, SYS_PS, SYS_UNLINK, SYS_DUP, SYS_DUP2, NSYSCALLS };

uint64_t syscall_count[NSYSCALLS];


static int64_t sys_write(int fd, const char *buf, uint64_t len)
{
    if (!user_range_ok(buf, len, false)) return -EFAULT;
    if (!current()->proc->fds[0] && (fd == 1 || fd == 2)) {   /* Lab 8 programs: no descriptors */
        for (uint64_t i = 0; i < len; i++) kprintf("%c", buf[i]);
        return len;
    }
    return sys_file(SYS_WRITE, fd, (uint64_t)buf, len);
}

static struct regs *syscall_irq(struct regs *r)
{
    uint64_t n = r->rax;
    if (n < NSYSCALLS) syscall_count[n]++;
    switch (n) {
    case SYS_EXIT:   return process_exit(r, (int)r->rdi);
    case SYS_WRITE:  r->rax = sys_write((int)r->rdi, (const char *)r->rsi, r->rdx); break;
    case SYS_GETPID: r->rax = current()->proc->pid; break;
    default:         r->rax = sys_more(r); break;                 /* Labs 9-12 */
    }
    return r;
}

void syscall_init(void) { irq_register(0x80, syscall_irq); }
