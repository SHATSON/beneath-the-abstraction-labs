/* main.c - a Zephyr blinky whose period is set from the shell. The LED comes from the device tree. */
#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/shell/shell.h>

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static atomic_t period_ms = ATOMIC_INIT(500);
static atomic_t toggles;

static void blink(void *a, void *b, void *c) {
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    for (;;) {
        gpio_pin_toggle_dt(&led);
        atomic_inc(&toggles);
        k_msleep(atomic_get(&period_ms));
    }
}
K_THREAD_DEFINE(blinker, 512, blink, NULL, NULL, NULL, 5, 0, 0);

static int cmd_blink(const struct shell *sh, size_t argc, char **argv) {
    if (argc == 2) atomic_set(&period_ms, strtol(argv[1], NULL, 10));
    shell_print(sh, "period %ld ms, %ld toggles, uptime %lld ms",
                (long)atomic_get(&period_ms), (long)atomic_get(&toggles), k_uptime_get());
    return 0;
}
SHELL_CMD_ARG_REGISTER(blink, NULL, "blink [period_ms]: show or set the LED period", cmd_blink, 1, 1);

int main(void) {
    if (!gpio_is_ready_dt(&led)) return -1;
    gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    printk("LED on %s pin %d\n", led.port->name, led.pin);
    return 0;
}
