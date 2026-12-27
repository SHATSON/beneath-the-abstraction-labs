/* layout.c - see where padding goes, then remove it by reordering fields. */
#include <stddef.h>
#include <stdio.h>

struct record {            /* fields in "natural" reading order */
    char   flag;
    double value;
    short  id;
    void  *next;
    char   tag;
    int    count;
};

struct record_packed {     /* same fields, largest alignment first */
    double value;
    void  *next;
    int    count;
    short  id;
    char   flag;
    char   tag;
};

#define SHOW(type, field) \
    printf("  %-6s offset %2zu size %zu\n", #field, offsetof(type, field), sizeof(((type *)0)->field))

int main(void)
{
    printf("struct record: size %zu, align %zu\n", sizeof(struct record), _Alignof(struct record));
    SHOW(struct record, flag);  SHOW(struct record, value); SHOW(struct record, id);
    SHOW(struct record, next);  SHOW(struct record, tag);   SHOW(struct record, count);

    printf("struct record_packed: size %zu, align %zu\n",
           sizeof(struct record_packed), _Alignof(struct record_packed));
    SHOW(struct record_packed, value); SHOW(struct record_packed, next);
    SHOW(struct record_packed, count); SHOW(struct record_packed, id);
    SHOW(struct record_packed, flag);  SHOW(struct record_packed, tag);

    /* Lock the layout in: the build fails if someone adds padding later. */
    _Static_assert(sizeof(struct record_packed) == 24, "record_packed grew");

    printf("1,000,000 records: %zu MB vs %zu MB\n",
           sizeof(struct record) * 1000000 / 1000000,
           sizeof(struct record_packed) * 1000000 / 1000000);
    return 0;
}
