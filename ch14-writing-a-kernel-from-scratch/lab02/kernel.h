/* kernel.h - declarations shared by the whole kernel */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* string.c */
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
void *memmove(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strncpy0(char *d, const char *s, size_t n);

/* serial.c, fb.c, kprintf.c */
void serial_init(void);
void serial_putc(char c);
void fb_init(void);
void fb_putc(char c);
void kprintf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
__attribute__((noreturn)) void panic(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define ALIGN_UP(x, a)   (((x) + (a) - 1) & ~((uint64_t)(a) - 1))
#define ALIGN_DOWN(x, a) ((x) & ~((uint64_t)(a) - 1))
#define PAGE_SIZE 4096

/* pic.c, input.c */
struct regs;
void pic_init(void);
void pic_unmask(int irq);
void pic_eoi(int irq);
void timer_init(void);
void sleep_ms(uint64_t ms);
extern volatile uint64_t ticks;
void input_init(void);
int input_getc(void);
extern bool debug_keys;

/* sched.c (Lab 7); until then the tick handler just returns the current frame */
struct regs *sched_tick(struct regs *r);

/* pmm.c */
extern uint64_t hhdm;
#define P2V(p) ((void *)((uint64_t)(p) + hhdm))
#define V2P(v) ((uint64_t)(v) - hhdm)
void pmm_init(void);
uint64_t pmm_alloc(void);
void pmm_free(uint64_t phys);
uint64_t pmm_free_count(void);

/* heap.c */
void *kmalloc(size_t n);
void kfree(void *p);
void heap_stats(void);

/* process.c (Lab 8) */
struct process;
uint64_t process_pml4(struct process *p);

/* syscall.c, process.c */
void syscall_init(void);
int64_t sys_more(struct regs *r);
extern bool debug_proc;

/* initrd.c, syscall2.c */
void initrd_init(void);
void initrd_foreach(void (*fn)(const char *name, const void *data, uint64_t size, bool dir));
int64_t sys_file(int n, uint64_t a, uint64_t b, uint64_t c);
struct process;
void process_inherit_fds(struct process *c, struct process *parent);

/* vfs.c (Lab 10), smp.c (Lab 11) */
void vfs_init(void);
void smp_init(void);
