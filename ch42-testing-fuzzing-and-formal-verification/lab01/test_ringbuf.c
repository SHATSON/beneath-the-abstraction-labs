/* test_ringbuf.c - hand-written unit tests for the ring buffer (Lab 1). */
#include <stdio.h>
#include "ringbuf.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void test_fifo_order(void) {
    ringbuf r; int v;
    CHECK(rb_init(&r, 4) == 0);
    for (int i = 0; i < 3; i++) CHECK(rb_push(&r, i) == 0);
    for (int i = 0; i < 3; i++) { CHECK(rb_pop(&r, &v) == 0); CHECK(v == i); }
    CHECK(rb_pop(&r, &v) == -1);
    rb_free(&r);
}

static void test_growth(void) {
    ringbuf r; int v;
    CHECK(rb_init(&r, 2) == 0);
    for (int i = 0; i < 10; i++) CHECK(rb_push(&r, i) == 0);
    CHECK(rb_len(&r) == 10);
    for (int i = 0; i < 10; i++) { CHECK(rb_peek(&r, i, &v) == 0); CHECK(v == i); }
    CHECK(rb_peek(&r, 10, &v) == -1);
    rb_free(&r);
}

static void test_wraparound(void) {
    ringbuf r; int v;
    CHECK(rb_init(&r, 4) == 0);
    for (int i = 0; i < 4; i++) rb_push(&r, i);
    rb_pop(&r, &v); rb_pop(&r, &v);              /* head moves to 2 */
    rb_push(&r, 4); rb_push(&r, 5);              /* these wrap to slots 0 and 1 */
    for (int i = 2; i < 6; i++) { CHECK(rb_pop(&r, &v) == 0); CHECK(v == i); }
    rb_free(&r);
}

int main(void) {
    test_fifo_order(); test_growth(); test_wraparound();
    printf("%s (%d failures)\n", failures ? "FAILED" : "all tests passed", failures);
    return failures != 0;
}
