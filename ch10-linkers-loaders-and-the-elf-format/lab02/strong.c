/* strong.c */
#include <stdio.h>
int maybe = 1000;                                   /* strong: wins over the weak one */
void optional_hook(void) { puts("hook called"); }   /* now the weak reference resolves */
