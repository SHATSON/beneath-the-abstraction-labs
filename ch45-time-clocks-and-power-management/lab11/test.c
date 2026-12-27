/* test.c - every timer must fire exactly once, at exactly its expiry tick, whatever its distance
 * (including distances that need every level of the wheel), and never after being cancelled. */
#include <stdio.h>
#include <stdlib.h>
#include "timers.h"
#define M 200000
static uint64_t exp_at[M]; static int fired[M], cancelled[M], bad;
static void on_fire(uint32_t id, uint64_t tick) {
    if (tick != exp_at[id] || fired[id] || cancelled[id]) bad++;
    fired[id]++;
}
int main(void) {
    struct tq *q = tq_new(M, on_fire); srand(45); uint64_t now = 0;
    for (uint32_t i = 0; i < M; i++) {
        uint64_t d = 1 + (uint64_t)rand() % (i % 4 == 0 ? 20000000 : i % 4 == 1 ? 300000 : i % 4 == 2 ? 5000 : 64);
        exp_at[i] = now + d; tq_add(q, i, exp_at[i]);
        if (i % 7 == 0) { tq_cancel(q, i); cancelled[i] = 1; }
        if (i % 1000 == 0) tq_advance(q, ++now);
    }
    tq_advance(q, now + 20000001);
    long missing = 0; for (uint32_t i = 0; i < M; i++) missing += !cancelled[i] && fired[i] != 1;
    printf("%d wrong firings, %ld timers that never fired\n", bad, missing);
    return bad || missing;
}
