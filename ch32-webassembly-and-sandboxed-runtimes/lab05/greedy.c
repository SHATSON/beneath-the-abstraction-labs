/* greedy.c - a misbehaving plugin: it loops forever on input that starts with '!',
 * and otherwise writes far outside its linear memory.
 * Build: clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -Wl,--export-dynamic -o greedy.wasm greedy.c */
#define EXPORT __attribute__((visibility("default")))
static unsigned char heap[4096]; static int top;
EXPORT const char *name(void) { return "greedy (C)"; }
EXPORT void *alloc(int n) { void *p = heap + top; top += (n + 7) & ~7; return p; }
EXPORT int transform(const char *in, int n, char *out, int cap) {
    volatile int spin = 1;
    if (in[0] == '!') while (spin) {}               /* never returns */
    char *far = (char *)0x7ffffff0;                 /* 2 GiB: far beyond this module's memory */
    *far = 1;                                       /* traps: out of bounds */
    return 0;
}
