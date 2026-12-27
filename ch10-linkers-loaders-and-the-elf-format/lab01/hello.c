/* hello.c - a small program with something in every kind of section. */
#include <stdio.h>

int counter = 42;                 /* initialized data  -> .data   */
int zeroed[1000];                 /* zero-initialized  -> .bss    */
const char greeting[] = "hello";  /* read-only data    -> .rodata */

int main(void)                    /* code              -> .text   */
{
    counter++;
    printf("%s, counter = %d, zeroed[7] = %d\n", greeting, counter, zeroed[7]);
    return 0;
}
