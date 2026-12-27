/* bounds.c - an off-by-one read past the end of an array, and what the optimizer does
 * with it. (After an example by Raymond Chen.) */
#include <stdio.h>

int table[4] = { 10, 20, 30, 40 };

/* Bug: i <= 4 reads table[4], which doesn't exist. */
__attribute__((noinline)) int exists_in_table(int v)
{
    for (int i = 0; i <= 4; i++)
        if (table[i] == v) return 1;
    return 0;
}

int main(void)
{
    printf("exists_in_table(30) = %d\n", exists_in_table(30));
    printf("exists_in_table(99) = %d\n", exists_in_table(99));
    return 0;
}
