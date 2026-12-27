/* inventory.c - a small program with a crash in it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct item {
    char name[16];
    int quantity;
    struct item *next;
};

static struct item *add(struct item *head, const char *name, int qty)
{
    struct item *it = malloc(sizeof *it);
    strncpy(it->name, name, sizeof it->name - 1);
    it->name[sizeof it->name - 1] = '\0';
    it->quantity = qty;
    it->next = head;
    return it;
}

static struct item *find(struct item *head, const char *name)
{
    for (struct item *p = head; p; p = p->next)
        if (strcmp(p->name, name) == 0)
            return p;
    return NULL;
}

static int total(struct item *head)
{
    int sum = 0;
    for (struct item *p = head; p; p = p->next)
        sum += p->quantity;
    return sum;
}

int main(int argc, char **argv)
{
    struct item *inv = NULL;
    inv = add(inv, "bolts", 120);
    inv = add(inv, "nuts", 300);
    inv = add(inv, "washers", 75);
    const char *wanted = argc > 1 ? argv[1] : "screws";
    printf("total items: %d\n", total(inv));
    printf("%s: %d in stock\n", wanted, find(inv, wanted)->quantity);   /* bug: find may return NULL */
    return 0;
}
