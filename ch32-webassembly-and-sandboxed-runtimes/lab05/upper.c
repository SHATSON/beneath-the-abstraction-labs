/* upper.c - a plugin in C: uppercase ASCII letters. No libc; the host provides host_log.
 * Build: clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -Wl,--export-dynamic -o upper.wasm upper.c */
#define EXPORT __attribute__((visibility("default")))
__attribute__((import_module("env"), import_name("host_log"))) void host_log(const char *p, int n);

static unsigned char heap[65536];               /* a trivial bump allocator for the host */
static int top;
EXPORT const char *name(void) { return "upper (C)"; }
EXPORT void *alloc(int n) { void *p = heap + top; top += (n + 7) & ~7; return p; }
EXPORT int transform(const char *in, int n, char *out, int cap) {
    if (n > cap) return -1;
    for (int i = 0; i < n; i++) out[i] = (in[i] >= 'a' && in[i] <= 'z') ? in[i] - 32 : in[i];
    host_log("upper: done", 11);
    return n;
}
