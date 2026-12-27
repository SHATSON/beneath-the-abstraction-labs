/* periph.h - LM3S6965 peripheral registers used in Lab 4 (from the data sheet). */
#include <stdint.h>
#define REG(a) (*(volatile uint32_t *)(a))
/* GPIO (PL061): DIR, DEN, and address-masked DATA */
#define GPIO_C 0x40006000u
#define GPIO_D 0x40007000u
#define GPIO_DIR(b) REG((b) + 0x400)
#define GPIO_DEN(b) REG((b) + 0x51C)
#define GPIO_PIN(b, p) REG((b) + ((1u << (p)) << 2))
/* UART0 (PL011) */
#define UART0_DR   REG(0x4000C000)
#define UART0_IMSC REG(0x4000C038)   /* interrupt mask: bit 4 RX, bit 6 RX timeout */
#define UART0_ICR  REG(0x4000C044)
/* SSI0 (PL022 SPI master) */
#define SSI0_CR0  REG(0x40008000)    /* frame format, data size */
#define SSI0_CR1  REG(0x40008004)    /* bit 1 SSE enable */
#define SSI0_DR   REG(0x40008008)
#define SSI0_SR   REG(0x4000800C)    /* bit 1 TNF, bit 2 RNE, bit 4 BSY */
#define SSI0_CPSR REG(0x40008010)    /* clock prescaler */
/* I2C0 master */
#define I2C0_MSA  REG(0x40020000)    /* slave address << 1 | R/S */
#define I2C0_MCS  REG(0x40020004)    /* write: control; read: status (bit 0 BUSY, bit 1 ERROR) */
#define I2C0_MDR  REG(0x40020008)
#define I2C0_MTPR REG(0x4002000C)    /* SCL timer period */
#define I2C0_MCR  REG(0x40020020)    /* bit 4 MFE: master enable */
