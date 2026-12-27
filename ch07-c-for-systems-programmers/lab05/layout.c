/* layout.c - how C lays out structures in memory: alignment, padding, packing, and a
 * variable-length structure with a flexible array member. */
#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct careless {           /* fields in "natural" reading order */
    char     tag;
    double   value;
    char     flag;
    int32_t  count;
    char     kind;
};

struct careful {            /* same fields, largest alignment first */
    double   value;
    int32_t  count;
    char     tag, flag, kind;
};

struct __attribute__((packed)) wire {    /* a network header: exact bytes, no padding */
    uint8_t  version;
    uint32_t length;        /* misaligned: at offset 1 */
    uint16_t port;
};

/* A message whose payload length varies: the header and data in one allocation. */
struct message {
    uint32_t len;
    char     data[];        /* flexible array member: no size, must be last */
};

/* Compile-time checks: the build fails if a layout assumption breaks. */
_Static_assert(sizeof(struct wire) == 7, "wire header must be exactly 7 bytes");
_Static_assert(offsetof(struct careful, count) == 8, "count follows value");

#define SHOW(T, f) printf("  %-8s offset %2zu size %zu\n", #f, offsetof(T, f), sizeof(((T *)0)->f))

int main(void)
{
    printf("struct careless: sizeof %zu, alignof %zu\n", sizeof(struct careless), alignof(struct careless));
    SHOW(struct careless, tag); SHOW(struct careless, value); SHOW(struct careless, flag);
    SHOW(struct careless, count); SHOW(struct careless, kind);
    printf("struct careful: sizeof %zu\n", sizeof(struct careful));
    printf("struct wire (packed): sizeof %zu, length at offset %zu\n",
           sizeof(struct wire), offsetof(struct wire, length));

    const char *text = "hello, flexible array";
    struct message *m = malloc(sizeof *m + strlen(text) + 1);
    m->len = (uint32_t)strlen(text);
    memcpy(m->data, text, m->len + 1);
    printf("message: header %zu bytes + %u data bytes: \"%s\"\n", sizeof *m, m->len, m->data);
    free(m);
    return 0;
}
