/* syscall2.c - spawn, wait, sbrk, sleep, read, ps (Lab 9), and the file calls (Lab 10) */
#include "arch.h"
#include "io.h"
#include "kernel.h"
#include "process.h"
#include "vmm.h"

#define ENOENT 2
#define E2BIG  7
#define ENOEXEC 8
#define ECHILD 10
#define ENOMEM 12
#define EFAULT 14
#define EINVAL 22

enum { SYS_EXIT, SYS_WRITE, SYS_READ, SYS_GETPID, SYS_SLEEP, SYS_SPAWN, SYS_WAIT,
       SYS_OPEN, SYS_CLOSE, SYS_SBRK, SYS_READDIR, SYS_PS, SYS_UNLINK };

/* Copy a NUL-terminated string from user memory, checking every byte's page. */
static int fetch_str(const char *u, char *k, int max)
{
    for (int i = 0; i < max; i++) {
        if (!user_range_ok(u + i, 1, false)) return -EFAULT;
        k[i] = u[i];
        if (!k[i]) return i;
    }
    return -E2BIG;
}

__attribute__((weak)) const void *exec_lookup(const char *path, uint64_t *size)
{
    extern const void *initrd_find(const char *path, uint64_t *size);
    return initrd_find(path, size);                    /* Lab 9: straight from the tar file */
}

#define MAX_ARGS 16
/* Create a process from an executable file, with argv laid out on its stack. */
int64_t do_spawn(const char *path, int argc, char args[][64], struct process *parent)
{
    uint64_t size;
    const void *img = exec_lookup(path, &size);
    if (!img) return -ENOENT;
    const char *err;
    const char *base = path;
    for (const char *c = path; *c; c++) if (*c == '/') base = c + 1;
    struct process *p = elf_load(base, img, size, &err);
    if (!p) { kprintf("[kernel] spawn %s: %s\n", path, err); return -ENOEXEC; }
    p->parent = parent;

    /* Lay out argv at the top of the new stack: strings, then the pointer array. */
    uint64_t sp = USER_STACK_TOP, ptrs[MAX_ARGS + 1];
    for (int i = argc - 1; i >= 0; i--) {
        uint64_t n = strlen(args[i]) + 1;
        sp -= n;
        copy_to_user_space(p, sp, args[i], n);
        ptrs[i] = sp;
    }
    ptrs[argc] = 0;
    sp = ALIGN_DOWN(sp - (argc + 1) * 8, 16);
    copy_to_user_space(p, sp, ptrs, (argc + 1) * 8);
    uint64_t argv_addr = sp;
    sp -= 8;                                           /* as if _start had been called */
    process_inherit_fds(p, parent);                    /* Lab 10 */
    process_start(p, p->entry, sp, argc, argv_addr);
    return p->pid;
}

static int64_t sys_spawn(const char *upath, char *const *uargv)
{
    char path[64], args[MAX_ARGS][64];
    int argc = 0;
    if (fetch_str(upath, path, sizeof path) < 0) return -EFAULT;
    for (; uargv; argc++) {
        if (!user_range_ok(uargv + argc, 8, false)) return -EFAULT;
        if (!uargv[argc]) break;
        if (argc == MAX_ARGS) return -E2BIG;
        if (fetch_str(uargv[argc], args[argc], 64) < 0) return -EFAULT;
    }
    return do_spawn(path, argc, args, current()->proc);
}

void process_reap(struct process *p);

static int64_t sys_wait(int pid)
{
    struct process *c = process_find(pid);
    if (!c || c->parent != current()->proc) return -ECHILD;
    while (!c->exited) {
        __asm__ volatile("sti");                       /* let the timer run while we wait */
        thread_sleep(10);
    }
    int status = c->exit_status;
    process_reap(c);
    return status;
}

static int64_t sys_sbrk(int64_t inc)
{
    struct process *p = current()->proc;
    uint64_t old = p->brk;
    if (inc < 0 || inc > (64 << 20)) return -EINVAL;
    for (uint64_t v = ALIGN_UP(old, PAGE_SIZE); v < old + inc; v += PAGE_SIZE) {
        uint64_t f = pmm_alloc();
        if (!f) return -ENOMEM;
        vmm_map(p->pml4, v, f, PTE_U | PTE_W | PTE_NX);
    }
    p->brk = old + inc;
    return old;
}

int64_t console_read_line(char *buf, uint64_t len)
{
    uint64_t n = 0;                                    /* console: one line at most, echoed */
    while (n < len) {
        int c = input_getc();
        if (c < 0) { __asm__ volatile("sti"); thread_sleep(10); continue; }
        if (c == '\b') { if (n) { n--; kprintf("\b"); } continue; }
        kprintf("%c", c);
        buf[n++] = c;
        if (c == '\n') break;
    }
    return n;
}

int64_t sys_more(struct regs *r)
{
    switch (r->rax) {
    case SYS_READ:
        if (!user_range_ok((void *)r->rsi, r->rdx, true)) return -EFAULT;
        return sys_file(SYS_READ, r->rdi, r->rsi, r->rdx);
    case SYS_SLEEP: __asm__ volatile("sti"); thread_sleep(r->rdi); return 0;
    case SYS_SPAWN: return sys_spawn((const char *)r->rdi, (char *const *)r->rsi);
    case SYS_WAIT:  return sys_wait((int)r->rdi);
    case SYS_SBRK:  return sys_sbrk((int64_t)r->rdi);
    case SYS_PS:    process_list(); return 0;
    case SYS_OPEN: case SYS_CLOSE: case SYS_READDIR: case SYS_UNLINK: case 13: case 14:
        return sys_file(r->rax, r->rdi, r->rsi, r->rdx);
    }
    return -38;
}

__attribute__((weak)) void file_close_all(struct process *p) { (void)p; }
__attribute__((weak)) void process_inherit_fds(struct process *c, struct process *parent) { (void)c; (void)parent; }
__attribute__((weak)) int64_t sys_file(int n, uint64_t a, uint64_t b, uint64_t c) { (void)n; (void)a; (void)b; (void)c; return -38; }
