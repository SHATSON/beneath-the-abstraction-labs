/* main.c - run a periodic task set under FreeRTOS with rate-monotonic priorities and measure
   every job's response time; compare with the analysis in rta.py. Build with -DSET_B for set B. */
#include <stdio.h>
#include <stdarg.h>
#include "FreeRTOS.h"
#include "task.h"
#include "uart.h"

typedef struct { const char *name; uint32_t C, T; uint32_t worst, misses, jobs; uint8_t first[12]; } rt_task_t;
#ifdef SET_B
static rt_task_t set[] = { {"t1", 1, 4}, {"t2", 2, 6}, {"t3", 4, 10} };
#else
static rt_task_t set[] = { {"t1", 1, 4}, {"t2", 2, 6}, {"t3", 3, 12} };
#endif
#define N (sizeof set / sizeof set[0])
#define START 400                           /* common release time: the critical instant */
#define RUN   600                           /* ticks of observation: several hyperperiods */

static volatile uint32_t loops_per_ms;
static void burn(uint32_t ms) {             /* consume ms of CPU time (calibrated busy loop) */
    for (volatile uint32_t i = 0; i < ms * loops_per_ms; i++) { }
}

static void periodic(void *arg) {
    rt_task_t *t = arg;
    TickType_t release = START;
    vTaskDelayUntil(&(TickType_t){0}, START);           /* everyone waits for the same tick */
    while (release < START + RUN) {
        burn(t->C);
        uint32_t resp = xTaskGetTickCount() - release;  /* finish time minus release time */
        if (resp > t->worst) t->worst = resp;
        if (resp > t->T) t->misses++;
        if (t->jobs < 12) t->first[t->jobs] = (uint8_t)resp;
        t->jobs++;
        vTaskDelayUntil(&release, t->T);                /* next release, exactly T after the last */
    }
    vTaskSuspend(NULL);
}

static void report(void *arg) {             /* priority 0, shared with the idle task: runs when the set is done */
    (void)arg;
    vTaskDelay(START + RUN + 20);
    char b[80];
    for (unsigned i = 0; i < N; i++) {
        snprintf(b, sizeof b, "%s C=%lu T=%-2lu prio %u: %3lu jobs, worst response %2lu, misses %lu\n",
                 set[i].name, set[i].C, set[i].T, (unsigned)(N - i), set[i].jobs, set[i].worst, set[i].misses);
        puts_(b);
    }
    puts_("t3 responses, jobs 1-12:");
    for (int j = 0; j < 12; j++) { snprintf(b, sizeof b, " %u", set[N - 1].first[j]); puts_(b); }
    puts_("\n");
    vTaskSuspend(NULL);
}

static void calibrate(void *arg) {          /* highest priority, runs alone before the set starts */
    (void)arg;
    loops_per_ms = 1000;
    for (int pass = 0; pass < 3; pass++) {              /* time burn() itself and rescale */
        TickType_t t0 = xTaskGetTickCount() + 1;
        while (xTaskGetTickCount() < t0) { }            /* align to a tick edge */
        burn(100);
        uint32_t took = xTaskGetTickCount() - t0;       /* ticks for 100 "ms" */
        loops_per_ms = took ? loops_per_ms * 100 / took : loops_per_ms * 100;   /* 0: far too fast */
        char b[64]; snprintf(b, sizeof b, "pass %d: burn(100) took %lu ticks\n", pass, took); puts_(b);
    }
    vTaskDelete(NULL);
}

int main(void) {
    xTaskCreate(calibrate, "cal", 256, NULL, 4, NULL);
    for (unsigned i = 0; i < N; i++)                    /* rate-monotonic: shorter period, higher priority */
        xTaskCreate(periodic, set[i].name, 256, &set[i], N - i, NULL);
    xTaskCreate(report, "report", 256, NULL, 0, NULL);
    vTaskStartScheduler();
    for (;;) { }
}
void vApplicationStackOverflowHook(TaskHandle_t t, char *name) { (void)t; puts_("overflow "); puts_(name); for (;;) { } }
void vApplicationMallocFailedHook(void) { for (;;) { } }
void *_sbrk(int incr) { (void)incr; return (void *)-1; }
