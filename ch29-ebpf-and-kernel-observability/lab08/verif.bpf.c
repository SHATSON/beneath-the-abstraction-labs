// verif.bpf.c - one tracepoint program, compiled in several variants. Variant 0 is correct;
// variants 1..6 each contain one mistake that the verifier (or the compiler) must reject.
// Build: clang -O2 -g -target bpf -DV=N -c verif.bpf.c -o vN.o
#include <linux/bpf.h>
#include <bpf/bpf_helpers.h>

struct {
    __uint(type, BPF_MAP_TYPE_ARRAY);
    __uint(max_entries, 16);
    __type(key, __u32);
    __type(value, __u64);
} counts SEC(".maps");

SEC("tracepoint/syscalls/sys_enter_getppid")
int prog(void *ctx) {
    __u32 key = bpf_get_prandom_u32();              // a value the verifier knows nothing about
#if V == 1                                          // 1: use a map value without a NULL check
    __u64 *v = bpf_map_lookup_elem(&counts, &key);
    *v += 1;
#elif V == 2                                        // 2: index a stack array with an unchecked value
    __u64 arr[8] = {};
    arr[key] = 1;
    bpf_printk("%llu", arr[0]);
#elif V == 3                                        // 3: a loop the verifier can't prove finishes
    volatile __u32 n = key;
    for (__u32 i = 0; i != n; i += 2)               // n odd: never terminates
        bpf_printk("tick");
#elif V == 4                                        // 4: let a helper write past a stack buffer
    char buf[16];
    bpf_probe_read_kernel_str(buf, sizeof(buf) + 8, (void *)ctx);
#elif V == 5                                        // 5: more than 512 bytes of stack
    volatile char big[600];
    big[key & 511] = 1;
    bpf_printk("%d", big[0]);
#elif V == 6                                        // 6: correct code, but bpf_printk is GPL-only
    bpf_printk("key %u", key);
#else                                               // 0: correct
    key &= 15;                                      // bound the index...
    __u64 *v = bpf_map_lookup_elem(&counts, &key);
    if (v)                                          // ...and check for NULL
        __sync_fetch_and_add(v, 1);
#endif
    return 0;
}

#if V == 6                                          // 6: a GPL-only helper without a GPL licence
char LICENSE[] SEC("license") = "Proprietary";
#else
char LICENSE[] SEC("license") = "GPL";
#endif
