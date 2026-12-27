// procinfo.h: what the procinfo() system call reports about one process.
// Shared by the kernel and user programs, so both agree on the layout.
struct procinfo {
  int pid;
  int ppid;
  int state;          // enum procstate: 2 sleeping, 3 runnable, 4 running, 5 zombie
  int pad;
  uint64 sz;          // bytes of user memory
  uint64 nsyscalls;   // system calls made so far
  char name[16];
};
