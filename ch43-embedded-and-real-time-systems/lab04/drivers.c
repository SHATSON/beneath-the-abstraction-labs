/* drivers.c - minimal polled SPI and I2C drivers and an interrupt-driven UART receiver. */
#include "periph.h"
#include "nvic.h"

/* ---- UART0 receive: the ISR fills a ring buffer, main() drains it ---- */
static volatile uint8_t rx[16];
static volatile uint32_t rx_head, rx_tail;           /* head written only by ISR, tail only by main */
void UART0_IRQHandler(void) {
    while (!(REG(0x4000C018) & (1u << 4))) {         /* FR.RXFE clear: data waiting */
        uint8_t c = (uint8_t)UART0_DR;
        if (rx_head - rx_tail < sizeof rx) rx[rx_head++ % sizeof rx] = c;   /* drop if full */
    }
    UART0_ICR = (1u << 4) | (1u << 6);
}
void uart_rx_init(void) { UART0_IMSC = (1u << 4) | (1u << 6); NVIC_ISER0 = 1u << 5; }
int uart_getc(void) {                                /* -1 if nothing received */
    if (rx_tail == rx_head) return -1;
    return rx[rx_tail++ % sizeof rx];
}

/* ---- SPI (SSI0) to the SSD0323 OLED; PC7 selects command (0) or data (1) ---- */
static void gpio_set(uint32_t base, int pin, int v) {
    GPIO_DIR(base) |= 1u << pin; GPIO_DEN(base) |= 1u << pin;
    GPIO_PIN(base, pin) = v ? 0xFF : 0;
}
void spi_init(void) {
    gpio_set(GPIO_D, 0, 1);                          /* deselect the SD card sharing the bus */
    SSI0_CR1 = 0; SSI0_CPSR = 2; SSI0_CR0 = 0xC7;    /* SPI mode 3, 8-bit frames */
    SSI0_CR1 = 1u << 1;                              /* enable */
}
static void spi_byte(uint8_t b) {
    while (!(SSI0_SR & 2)) { }                       /* wait for room in the TX FIFO */
    SSI0_DR = b;
    while (SSI0_SR & 0x10) { }                       /* wait until the byte has shifted out */
    while (SSI0_SR & 4) (void)SSI0_DR;               /* SPI is full duplex: discard what came back */
}
void oled_cmd(uint8_t c) { gpio_set(GPIO_C, 7, 0); spi_byte(c); }
void oled_data(uint8_t d) { gpio_set(GPIO_C, 7, 1); spi_byte(d); }

/* ---- I2C0 master: write one register pointer, read n bytes ---- */
void i2c_init(void) { I2C0_MCR = 1u << 4; I2C0_MTPR = 9; }
static int i2c_wait(void) { while (I2C0_MCS & 1) { } return (I2C0_MCS & 2) ? -1 : 0; }
int i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *buf, int n) {
    I2C0_MSA = (uint32_t)addr << 1;                  /* write phase */
    I2C0_MDR = reg;
    I2C0_MCS = 0x7;                                  /* START | RUN | STOP: set the pointer */
    if (i2c_wait()) return -1;
    I2C0_MSA = ((uint32_t)addr << 1) | 1;            /* new transaction, read phase */
    for (int i = 0; i < n; i++) {
        uint32_t ctl = 0x1;                          /* RUN */
        if (i == 0) ctl |= 0x2;                      /* START */
        if (i < n - 1) ctl |= 0x8; else ctl |= 0x4;  /* ACK all but the last byte, then STOP */
        I2C0_MCS = ctl;
        if (i2c_wait()) return -1;
        buf[i] = (uint8_t)I2C0_MDR;
    }
    return 0;
}
