/* handlers.c - an event dispatcher that calls handlers through function pointers (Lab 7).
 * Bug: the table is filled through a generic pointer, and one entry has the wrong type. */
#include <stdio.h>
#include <string.h>

typedef int (*handler_t)(const char *msg);

static int on_login(const char *msg)  { printf("login: %s\n", msg); return 0; }
static int on_logout(const char *msg) { printf("logout: %s\n", msg); return 0; }
static int set_level(int level)       { printf("level now %d\n", level); return level; }  /* different type */

static void *registry[3];

int main(int argc, char **argv) {
    registry[0] = (void *)on_login;
    registry[1] = (void *)on_logout;
    registry[2] = (void *)set_level;                /* registered under the wrong signature */
    int which = argc > 1 ? argv[1][0] - '0' : 0;
    handler_t h = (handler_t)registry[which];
    return h("alice");
}
