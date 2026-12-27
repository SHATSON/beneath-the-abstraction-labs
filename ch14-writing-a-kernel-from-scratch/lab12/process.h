/* process.h - user processes */
#pragma once
#include <stdint.h>
#include "sched.h"

#define USER_STACK_TOP  0x00007ffffffff000ULL
#define USER_STACK_SIZE (64 * 1024)
#define MAX_FDS 16

struct file;
struct process {
    int pid;
    char name[16];
    uint64_t pml4;
    struct thread *thread;            /* one thread per process */
    struct process *parent;
    int exit_status;
    bool exited;
    uint64_t brk;                     /* end of the heap (Lab 9) */
    uint64_t entry;
    struct file *fds[MAX_FDS];        /* Lab 10 */
    struct process *next;
};

struct process *process_create(const char *name, const void *image, uint64_t size, uint64_t entry);
struct process *process_find(int pid);
struct process *process_alloc(const char *name);
void process_free(struct process *p);
void process_start(struct process *p, uint64_t entry, uint64_t rsp, uint64_t arg0, uint64_t arg1);
void copy_to_user_space(struct process *p, uint64_t v, const void *src, uint64_t len);
struct process *elf_load(const char *name, const uint8_t *img, uint64_t size, const char **err);
void process_list(void);
struct regs *process_exit(struct regs *r, int status);
bool user_range_ok(const void *p, uint64_t len, bool write);
