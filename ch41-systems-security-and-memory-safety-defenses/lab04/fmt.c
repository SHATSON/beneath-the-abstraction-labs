/* fmt.c - the format-string bug: user input used as a printf format (Lab 4). */
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    char msg[64];
    snprintf(msg, sizeof msg, "%s", argc > 1 ? argv[1] : "hello");
    printf(msg);                       /* BUG: should be printf("%s", msg) */
    printf("\n");
    return 0;
}
