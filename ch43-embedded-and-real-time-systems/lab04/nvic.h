/* nvic.h - the Cortex-M3 System Control Space registers used in Lab 3. */
#include <stdint.h>
#define SCS(off) (*(volatile uint32_t *)(0xE000E000u + (off)))
#define SYST_CSR   SCS(0x010)     /* SysTick control and status */
#define SYST_RVR   SCS(0x014)     /* reload value */
#define SYST_CVR   SCS(0x018)     /* current value (counts down) */
#define NVIC_ISER0 SCS(0x100)     /* interrupt set-enable, IRQs 0-31 */
#define NVIC_IPR(n) (*(volatile uint8_t *)(0xE000E400u + (n)))   /* one priority byte per IRQ */
#define NVIC_STIR  SCS(0xF00)     /* software trigger: write an IRQ number */
#define SCB_SHPR3  SCS(0xD20)     /* priorities of PendSV (bits 23:16) and SysTick (31:24) */
#define SCB_ICSR   SCS(0xD04)
