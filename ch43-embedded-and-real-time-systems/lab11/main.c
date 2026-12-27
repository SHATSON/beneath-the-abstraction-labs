/* main.c - the classic priority-inversion scenario, with and without priority inheritance. */
#include "kernel.h"
#include "uart.h"
static mutex_t m;
static char log[24][40]; static volatile int nlog;
static void note(const char *who, const char *what) {           /* "t=NN who what" into a buffer */
    char *p = log[nlog++]; uint32_t t = k_now();
    *p++ = 't'; *p++ = '='; *p++ = '0' + t / 10 % 10; *p++ = '0' + t % 10; *p++ = ' ';
    while (*who) *p++ = *who++;
    *p++ = ' ';
    while (*what) *p++ = *what++;
    *p = 0;
}
static void low(void)  { note("L", "locks");  k_lock(&m); k_burn(4); note("L", "unlocks"); k_unlock(&m); note("L", "done"); }
static void high(void) { k_sleep(1); note("H", "wants the lock"); k_lock(&m); note("H", "GOT the lock");
                         k_burn(1); k_unlock(&m); note("H", "done"); }
static void med(void)  { k_sleep(2); note("M", "starts 10 ticks of work"); k_burn(10); note("M", "done"); }
static void reporter(void) {
    k_sleep(30);
    puts_(k_inherit ? "--- with priority inheritance\n" : "--- without priority inheritance\n");
    for (int i = 0; i < nlog; i++) { puts_(log[i]); puts_("\n"); }
    for (;;) { }
}
int main(void) {
#ifdef INHERIT
    k_inherit = 1;
#endif
    k_create(low, 1, "L"); k_create(high, 3, "H"); k_create(med, 2, "M"); k_create(reporter, 4, "R");
    k_start();
}
