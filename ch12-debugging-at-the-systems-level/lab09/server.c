/* server.c - a "server" that has become slow. Where is it spending its time? */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

__attribute__((noinline)) static unsigned checksum(const char *s, size_t n)
{
    unsigned h = 0;
    for (size_t i = 0; i < n; i++) h = h * 31 + (unsigned char)s[i];
    return h;
}

__attribute__((noinline)) static int lookup(const char *key)   /* a linear scan that grew with the data */
{
    static char table[20000][32];
    static int filled;
    if (!filled) { for (int i = 0; i < 20000; i++) snprintf(table[i], 32, "user%05d", i); filled = 1; }
    for (int i = 0; i < 20000; i++)
        if (strcmp(table[i], key) == 0) return i;
    return -1;
}

static void handle_request(int n)
{
    char key[32], body[256];
    snprintf(key, sizeof key, "user%05d", (n * 7919) % 20000);
    memset(body, 'x', sizeof body);
    volatile unsigned c = checksum(body, sizeof body);
    volatile int id = lookup(key);
    (void)c; (void)id;
}

int main(void)
{
    for (unsigned long n = 0;; n++) {
        handle_request((int)n);
        if (n % 100000 == 0) usleep(1000);
    }
}
