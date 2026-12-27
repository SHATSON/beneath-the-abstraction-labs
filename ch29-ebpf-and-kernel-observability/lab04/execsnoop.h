/* execsnoop.h - the event record shared by the BPF program and the user-space loader. */
#pragma once
struct event {
    int pid, ppid;
    unsigned uid;
    char comm[16];
    char filename[128];
};
