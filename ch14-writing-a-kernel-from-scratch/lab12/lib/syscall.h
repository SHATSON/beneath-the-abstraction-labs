/* syscall.h - the user side of the system call interface */
#pragma once
#include <stdint.h>
#include <stddef.h>

enum { SYS_EXIT, SYS_WRITE, SYS_READ, SYS_GETPID, SYS_SLEEP, SYS_SPAWN, SYS_WAIT,
       SYS_OPEN, SYS_CLOSE, SYS_SBRK, SYS_READDIR, SYS_PS, SYS_UNLINK, SYS_DUP, SYS_DUP2 };

static inline int64_t syscall3(int64_t n, uint64_t a, uint64_t b, uint64_t c)
{
    int64_t ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "memory");
    return ret;
}

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  0x40
#define O_TRUNC  0x200
#define O_APPEND 0x400

static inline __attribute__((noreturn)) void exit(int s) { syscall3(SYS_EXIT, s, 0, 0); for (;;) ; }
static inline int64_t write(int fd, const void *b, size_t n) { return syscall3(SYS_WRITE, fd, (uint64_t)b, n); }
static inline int64_t read(int fd, void *b, size_t n) { return syscall3(SYS_READ, fd, (uint64_t)b, n); }
static inline int getpid(void) { return syscall3(SYS_GETPID, 0, 0, 0); }
static inline int sleep_ms(uint64_t ms) { return syscall3(SYS_SLEEP, ms, 0, 0); }
static inline int spawn(const char *path, char *const argv[]) { return syscall3(SYS_SPAWN, (uint64_t)path, (uint64_t)argv, 0); }
static inline int wait(int pid) { return syscall3(SYS_WAIT, pid, 0, 0); }
static inline int open(const char *p, int flags) { return syscall3(SYS_OPEN, (uint64_t)p, flags, 0); }
static inline int close(int fd) { return syscall3(SYS_CLOSE, fd, 0, 0); }
static inline void *sbrk(int64_t inc) { return (void *)syscall3(SYS_SBRK, inc, 0, 0); }
static inline int readdir(const char *dir, int i, char *name) { return syscall3(SYS_READDIR, (uint64_t)dir, i, (uint64_t)name); }
static inline int ps(void) { return syscall3(SYS_PS, 0, 0, 0); }
static inline int unlink(const char *p) { return syscall3(SYS_UNLINK, (uint64_t)p, 0, 0); }
static inline int dup(int fd) { return syscall3(SYS_DUP, fd, 0, 0); }
static inline int dup2(int fd, int nfd) { return syscall3(SYS_DUP2, fd, nfd, 0); }
