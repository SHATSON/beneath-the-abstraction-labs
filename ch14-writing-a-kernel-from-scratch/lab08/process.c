/* process.c - user processes: address spaces, entering ring 3, exiting, faults */
#include "io.h"
#include "kernel.h"
#include "process.h"
#include "spinlock.h"
#include "vmm.h"

static struct process *procs;
static int next_pid = 1;
static spinlock_t proc_lock;

uint64_t process_pml4(struct process *p) { return p->pml4; }

struct process *process_find(int pid)
{
    for (struct process *p = procs; p; p = p->next) if (p->pid == pid) return p;
    return NULL;
}

/* Map len bytes of fresh, zeroed user memory at v. */
static void map_user(struct process *p, uint64_t v, uint64_t len, uint64_t flags)
{
    for (uint64_t a = ALIGN_DOWN(v, PAGE_SIZE); a < v + len; a += PAGE_SIZE)
        if (vmm_translate(p->pml4, a, NULL) == (uint64_t)-1)
            vmm_map(p->pml4, a, pmm_alloc(), flags | PTE_U);
}

/* Copy into another address space through the direct map, page by page. */
void copy_to_user_space(struct process *p, uint64_t v, const void *src, uint64_t len)
{
    for (uint64_t done = 0; done < len; ) {
        uint64_t phys = vmm_translate(p->pml4, v + done, NULL);
        uint64_t chunk = PAGE_SIZE - ((v + done) & 0xfff);
        if (chunk > len - done) chunk = len - done;
        memcpy(P2V(phys), (const uint8_t *)src + done, chunk);
        done += chunk;
    }
}

struct process *process_alloc(const char *name)
{
    struct process *p = kmalloc(sizeof *p);
    memset(p, 0, sizeof *p);
    p->pid = next_pid++;
    strncpy0(p->name, name, sizeof p->name);
    p->pml4 = vmm_new_space();
    map_user(p, USER_STACK_TOP - USER_STACK_SIZE, USER_STACK_SIZE, PTE_W | PTE_NX);
    return p;
}

/* Give the process a thread whose first "return from interrupt" lands in ring 3. */
void process_start(struct process *p, uint64_t entry, uint64_t rsp, uint64_t arg0, uint64_t arg1)
{
    struct thread *t = thread_create(p->name, NULL, NULL);
    struct regs *r = t->frame;
    memset(r, 0, sizeof *r);
    r->rip = entry;
    r->cs = UCODE;
    r->ss = UDATA;
    r->rsp = rsp;
    r->rflags = 0x202;                /* IF=1: user code always runs with interrupts on */
    r->rdi = arg0; r->rsi = arg1;
    t->proc = p;
    p->thread = t;
    spin_lock(&proc_lock);
    p->next = procs; procs = p;
    spin_unlock(&proc_lock);
}

/* Lab 8: a flat binary loaded at a fixed address. */
struct process *process_create(const char *name, const void *image, uint64_t size, uint64_t entry)
{
    struct process *p = process_alloc(name);
    map_user(p, entry, size, 0);      /* code: read and execute, not writable */
    copy_to_user_space(p, entry, image, size);
    process_start(p, entry, USER_STACK_TOP, 0, 0);
    return p;
}

/* Free every user page and page table (PML4 entries 0-255); the kernel half is shared. */
void free_user_space(uint64_t pml4)
{
    uint64_t *l4 = P2V(pml4);
    for (int i = 0; i < 256; i++) {
        if (!(l4[i] & PTE_P)) continue;
        uint64_t *l3 = P2V(l4[i] & 0x000ffffffffff000ULL);
        for (int j = 0; j < 512; j++) {
            if (!(l3[j] & PTE_P)) continue;
            uint64_t *l2 = P2V(l3[j] & 0x000ffffffffff000ULL);
            for (int k = 0; k < 512; k++) {
                if (!(l2[k] & PTE_P)) continue;
                uint64_t *l1 = P2V(l2[k] & 0x000ffffffffff000ULL);
                for (int m = 0; m < 512; m++)
                    if (l1[m] & PTE_P) pmm_free(l1[m] & 0x000ffffffffff000ULL);
                pmm_free(V2P(l1));
            }
            pmm_free(V2P(l2));
        }
        pmm_free(V2P(l3));
    }
    pmm_free(pml4);
}

void file_close_all(struct process *p);
struct regs *schedule_from(struct regs *r);

/* Undo process_alloc for a process that never ran (a failed exec). */
void process_free(struct process *p)
{
    free_user_space(p->pml4);
    kfree(p);
}

/* Remove a process that has exited and been waited for. */
void process_reap(struct process *p)
{
    spin_lock(&proc_lock);
    for (struct process **q = &procs; *q; q = &(*q)->next)
        if (*q == p) { *q = p->next; break; }
    spin_unlock(&proc_lock);
    kfree(p);
}

void process_list(void)
{
    kprintf("  PID PPID STATE    NAME\n");
    for (struct process *p = procs; p; p = p->next)
        kprintf("  %3d %4d %-8s %s\n", p->pid, p->parent ? p->parent->pid : 0, p->exited ? "zombie" : "running", p->name);
}

/* Called on the dying thread's kernel stack, from a system call or a fault. */
struct regs *process_exit(struct regs *r, int status)
{
    struct process *p = current()->proc;
    file_close_all(p);
    write_cr3(kernel_pml4);           /* stop using the address space before freeing it */
    uint64_t before = pmm_free_count();
    free_user_space(p->pml4);
    p->pml4 = kernel_pml4;
    p->exit_status = status;
    p->exited = true;
    current()->state = T_DEAD;
    if (debug_proc)
        kprintf("[kernel] process %d (%s) exited with status %d; %lu pages freed\n",
                p->pid, p->name, status, pmm_free_count() - before);
    return schedule_from(r);
}

bool debug_proc = true;

struct regs *user_fault(struct regs *r)
{
    static const char *names[] = { [0] = "divide error", [6] = "invalid opcode",
        [13] = "general protection fault", [14] = "page fault" };
    struct process *p = current()->proc;
    if (!p) return NULL;
    kprintf("[kernel] process %d (%s) killed: %s at rip %lx", p->pid, p->name,
            r->vector < 15 && names[r->vector] ? names[r->vector] : "exception", r->rip);
    if (r->vector == 14) kprintf(", address %lx", read_cr2());
    kprintf("\n");
    return process_exit(r, 128 + (int)r->vector);
}

/* Is [p, p+len) ordinary user memory, mapped with the needed permission? */
bool user_range_ok(const void *ptr, uint64_t len, bool write)
{
    uint64_t a = (uint64_t)ptr;
    if (a + len < a || a + len > 0x0000800000000000ULL) return false;    /* overflow or kernel half */
    for (uint64_t v = ALIGN_DOWN(a, PAGE_SIZE); v < a + len; v += PAGE_SIZE) {
        uint64_t fl;
        if (vmm_translate(current()->proc->pml4, v, &fl) == (uint64_t)-1) return false;
        if (!(fl & PTE_U) || (write && !(fl & PTE_W))) return false;
    }
    return true;
}
