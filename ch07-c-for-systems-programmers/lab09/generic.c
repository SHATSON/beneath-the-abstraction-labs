/* generic.c - three techniques C programmers use instead of templates or classes:
 * X-macros, _Generic and intrusive data structures with container_of. */
#include <stddef.h>
#include <stdio.h>

/* ---- 1. X-macros: one list, many expansions, never out of sync ---- */
#define ERRORS(X)                                   \
    X(E_OK,       0, "success")                     \
    X(E_NOENT,    2, "no such file or directory")   \
    X(E_NOMEM,   12, "out of memory")               \
    X(E_INVAL,   22, "invalid argument")

enum error {
#define AS_ENUM(name, code, text) name = code,
    ERRORS(AS_ENUM)
#undef AS_ENUM
};

static const char *error_text(enum error e)
{
    switch (e) {
#define AS_CASE(name, code, text) case name: return #name ": " text;
    ERRORS(AS_CASE)
#undef AS_CASE
    }
    return "unknown error";
}

/* ---- 2. _Generic: choose a function by the static type of an expression (C11) ---- */
static void print_int(int x)            { printf("int %d\n", x); }
static void print_double(double x)      { printf("double %g\n", x); }
static void print_str(const char *x)    { printf("string \"%s\"\n", x); }
#define print(x) _Generic((x), int: print_int, double: print_double, \
                               char *: print_str, const char *: print_str)(x)

/* ---- 3. Intrusive lists and container_of, as in the Linux kernel ---- */
struct list_node { struct list_node *next, *prev; };

/* Given a pointer to a member, get a pointer to the structure that contains it. */
#define container_of(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))

static void list_init(struct list_node *h) { h->next = h->prev = h; }
static void list_add_tail(struct list_node *h, struct list_node *n)
{
    n->prev = h->prev; n->next = h;
    h->prev->next = n; h->prev = n;
}
static void list_del(struct list_node *n)
{
    n->prev->next = n->next; n->next->prev = n->prev;
    n->next = n->prev = n;
}

struct task {
    int id;
    const char *name;
    struct list_node run_queue;    /* a task can be on several lists at once... */
    struct list_node all_tasks;    /* ...with no extra allocations */
};

int main(void)
{
    puts("-- X-macros");
    enum error errs[] = { E_OK, E_NOENT, E_NOMEM, E_INVAL };
    for (int i = 0; i < 4; i++) printf("%2d  %s\n", errs[i], error_text(errs[i]));

    puts("-- _Generic");
    print(42);
    print(2.5);
    print("hello");

    puts("-- intrusive lists");
    struct list_node runq, all;
    list_init(&runq);
    list_init(&all);
    struct task t[3] = { { 1, "init", {0}, {0} }, { 2, "shell", {0}, {0} }, { 3, "editor", {0}, {0} } };
    for (int i = 0; i < 3; i++) { list_add_tail(&all, &t[i].all_tasks); list_add_tail(&runq, &t[i].run_queue); }
    list_del(&t[1].run_queue);                       /* shell blocks: off the run queue */
    printf("run queue:");
    for (struct list_node *n = runq.next; n != &runq; n = n->next)
        printf(" %s", container_of(n, struct task, run_queue)->name);
    printf("\nall tasks:");
    for (struct list_node *n = all.next; n != &all; n = n->next)
        printf(" %s", container_of(n, struct task, all_tasks)->name);
    printf("\n");
    return 0;
}
