/* ub.c - three functions whose behavior is undefined for some inputs, and what the
 * optimizer does with that permission. */
#include <stdbool.h>

/* 1. Signed overflow is undefined, so x + 1 > x "is always true". */
bool plus_one_is_bigger(int x)
{
    return x + 1 > x;
}

/* 2. Dereferencing NULL is undefined, so after *p, p "cannot be NULL". */
int read_then_check(int *p)
{
    int v = *p;
    if (p == 0) return -1;      /* dead code, as far as the compiler is concerned */
    return v;
}

/* 3. Reading table[4] is undefined, so the loop "must" return before i reaches 4. */
int table[4];
bool exists_in_table(int v)
{
    for (int i = 0; i <= 4; i++)    /* off-by-one: <= should be < */
        if (table[i] == v) return true;
    return false;
}
