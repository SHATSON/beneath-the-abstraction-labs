/* syms.c - one of every kind of symbol. */
int global_init = 1;                    /* defined, global, initialized          */
int global_zero;                        /* defined, global, zero (bss)           */
static int file_local = 2;              /* defined, local: invisible to linker   */
extern int defined_elsewhere;           /* undefined: another file must define it */
__attribute__((weak)) int maybe = 3;    /* weak: may be overridden by a strong one */
__attribute__((weak)) void optional_hook(void);   /* weak undefined: may be NULL */
const int answer = 42;                  /* read-only data                        */

static int helper(int x) { return x * file_local; }   /* local function */

int api(int x)                          /* global function */
{
    static int calls;                   /* function-local static: a local symbol */
    calls++;
    if (optional_hook) optional_hook();
    return helper(x) + defined_elsewhere + maybe + calls;
}
