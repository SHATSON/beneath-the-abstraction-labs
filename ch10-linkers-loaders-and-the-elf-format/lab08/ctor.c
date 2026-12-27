/* ctor.c - who runs before main, in what order */
#include <stdio.h>
#include <stdlib.h>
__attribute__((constructor(101))) static void early(void) { puts("constructor 101 (early)"); }
__attribute__((constructor))      static void plain(void) { puts("constructor (default priority)"); }
__attribute__((destructor))       static void bye(void)   { puts("destructor"); }
static void at_exit_handler(void) { puts("atexit handler"); }
int main(void) { atexit(at_exit_handler); puts("main"); return 0; }
