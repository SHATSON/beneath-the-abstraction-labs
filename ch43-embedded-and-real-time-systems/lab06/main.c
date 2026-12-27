/* main.c - a FreeRTOS application: a periodic sampler feeds a queue, a logger drains it, and an
   interrupt hands work to a high-priority task through a semaphore. The UART is shared under a mutex. */
#include <stdio.h>
#include <stdarg.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "uart.h"

#define REG(a) (*(volatile uint32_t *)(a))
#define NVIC_ISER0 REG(0xE000E100)
#define NVIC_STIR  REG(0xE000EF00)
#define NVIC_IPR(n) (*(volatile uint8_t *)(0xE000E400u + (n)))
#define IRQ_GPIOF 30                         /* a spare interrupt line, triggered by software */

static QueueHandle_t samples;                /* sampler -> logger */
static SemaphoreHandle_t uart_mutex;         /* one writer at a time */
static SemaphoreHandle_t irq_sem;            /* ISR -> handler task */

static void say(const char *fmt, ...);       /* printf to the UART, under the mutex */

typedef struct { uint32_t seq; TickType_t when; int32_t value; } sample_t;

static void sampler(void *arg) {             /* priority 2: produces a sample every 10 ms */
    (void)arg;
    TickType_t last = xTaskGetTickCount();
    for (uint32_t seq = 0; seq < 6; seq++) {
        sample_t s = { seq, xTaskGetTickCount(), (int32_t)(seq * seq) };
        xQueueSend(samples, &s, portMAX_DELAY);
        if (seq == 3) NVIC_STIR = IRQ_GPIOF;     /* simulate an external event mid-run */
        vTaskDelayUntil(&last, pdMS_TO_TICKS(10));
    }
    vTaskDelete(NULL);
}

static void logger(void *arg) {              /* priority 1: consumes and prints */
    (void)arg;
    sample_t s;
    for (;;) {
        xQueueReceive(samples, &s, portMAX_DELAY);
        say("t=%3lu logger: sample %lu value %ld (taken at t=%lu)\n",
            (unsigned long)xTaskGetTickCount(), (unsigned long)s.seq, (long)s.value, (unsigned long)s.when);
    }
}

void GPIOF_IRQHandler(void) {                /* keep the ISR short: just signal the task */
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(irq_sem, &woken);
    portYIELD_FROM_ISR(woken);               /* switch on exit if the handler task is now ready */
}

static void irq_task(void *arg) {            /* priority 3: deferred interrupt processing */
    (void)arg;
    for (;;) {
        xSemaphoreTake(irq_sem, portMAX_DELAY);
        say("t=%3lu irq_task: handling the event\n", (unsigned long)xTaskGetTickCount());
    }
}

static void monitor(void *arg) {             /* priority 4: reports once the work is done */
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(100));
    TaskStatus_t st[8]; UBaseType_t n = uxTaskGetSystemState(st, 8, NULL);
    say("t=%3lu monitor: %lu tasks, free heap %u bytes\n", (unsigned long)xTaskGetTickCount(),
        (unsigned long)n, (unsigned)xPortGetFreeHeapSize());
    for (UBaseType_t i = 0; i < n; i++)
        say("  %-8s prio %lu  stack headroom %3u words  state %d\n", st[i].pcTaskName,
            (unsigned long)st[i].uxCurrentPriority, (unsigned)st[i].usStackHighWaterMark, st[i].eCurrentState);
    vTaskSuspend(NULL);
}

static void say(const char *fmt, ...) {
    char buf[96]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    xSemaphoreTake(uart_mutex, portMAX_DELAY);
    puts_(buf);
    xSemaphoreGive(uart_mutex);
}

int main(void) {
    samples = xQueueCreate(4, sizeof(sample_t));
    uart_mutex = xSemaphoreCreateMutex();
    irq_sem = xSemaphoreCreateBinary();
    NVIC_IPR(IRQ_GPIOF) = 6 << 5;            /* below configMAX_SYSCALL_INTERRUPT_PRIORITY: may use FromISR */
    NVIC_ISER0 = 1u << IRQ_GPIOF;
    xTaskCreate(logger,   "logger",   256, NULL, 1, NULL);
    xTaskCreate(sampler,  "sampler",  256, NULL, 2, NULL);
    xTaskCreate(irq_task, "irq_task", 256, NULL, 3, NULL);
    xTaskCreate(monitor,  "monitor",  256, NULL, 4, NULL);
    puts_("starting scheduler\n");
    vTaskStartScheduler();                   /* does not return */
    for (;;) { }
}

void vApplicationStackOverflowHook(TaskHandle_t t, char *name) { (void)t; puts_("stack overflow: "); puts_(name); for (;;) { } }
void vApplicationMallocFailedHook(void) { puts_("malloc failed\n"); for (;;) { } }
/* The C library's malloc must never be used: FreeRTOS has its own heap (heap_4.c). */
void *_sbrk(int incr) { (void)incr; return (void *)-1; }
