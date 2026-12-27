// noexec_tmp.bpf.c - a BPF LSM program that forbids executing any file under /tmp/,
// the way a "noexec" mount would, but enforced by a security hook for every file system.
// The hook runs when the kernel checks an exec (security_bprm_check); returning -EPERM denies it.
#include "vmlinux.h"
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_tracing.h>
#include <bpf/bpf_core_read.h>

#define EPERM 1

struct {
    __uint(type, BPF_MAP_TYPE_ARRAY);
    __uint(max_entries, 2);
    __type(key, __u32);
    __type(value, __u64);
} stats SEC(".maps");                       // [0] = execs allowed, [1] = execs denied

SEC("lsm/bprm_check_security")
int BPF_PROG(deny_tmp_exec, struct linux_binprm *bprm, int ret) {
    if (ret != 0)                           // an earlier LSM already denied it
        return ret;
    char path[8] = {};
    bpf_probe_read_kernel_str(path, sizeof(path), BPF_CORE_READ(bprm, filename));
    __u32 k = (path[0] == '/' && path[1] == 't' && path[2] == 'm' && path[3] == 'p' && path[4] == '/');
    __u64 *n = bpf_map_lookup_elem(&stats, &k);
    if (n)
        __sync_fetch_and_add(n, 1);
    if (k) {
        bpf_printk("denied exec of %s by pid %d", BPF_CORE_READ(bprm, filename), bpf_get_current_pid_tgid() >> 32);
        return -EPERM;
    }
    return 0;
}

char LICENSE[] SEC("license") = "GPL";
