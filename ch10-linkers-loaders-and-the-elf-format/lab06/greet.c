/* greet.c - a tiny shared library, version 1 */
#include <stdio.h>
int greet_count;
void greet(const char *who) { printf("hello, %s (call %d)\n", who, ++greet_count); }
