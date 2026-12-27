/* main.c - a tiny sensor console: 't' reads a TMP105 over I2C, prints it on the UART
   and draws it on the OLED over SPI. */
#include "uart.h"
void uart_rx_init(void); int uart_getc(void);
void spi_init(void); void oled_cmd(uint8_t); void oled_data(uint8_t);
void i2c_init(void); int i2c_read_reg(uint8_t, uint8_t, uint8_t *, int);

#define TMP105 0x48
static const uint8_t font[12][5] = {        /* 5x7 column-major glyphs: 0-9, '.', 'C' */
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},{0x36,0x49,0x49,0x49,0x36},
    {0x06,0x49,0x49,0x29,0x1E},{0x00,0x60,0x60,0x00,0x00},{0x3E,0x41,0x41,0x41,0x22}};

static void draw(const char *s) {           /* each glyph pixel becomes a 2x3-pixel block */
    static uint8_t fb[64][64];              /* 128x64 pixels, 4 bits each, 2 per byte */
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) fb[y][x] = 0;
    for (int i = 0; s[i]; i++) {
        int g = s[i] == '.' ? 10 : s[i] == 'C' ? 11 : s[i] - '0';
        for (int col = 0; col < 5; col++) for (int row = 0; row < 7; row++)
            if (font[g][col] >> row & 1)
                for (int dy = 0; dy < 3; dy++)
                    fb[21 + row * 3 + dy][11 + i * 7 + col] = 0xFF;   /* one byte = two pixels */
    }
    oled_cmd(0x15); oled_cmd(0); oled_cmd(63);        /* column window */
    oled_cmd(0x75); oled_cmd(0); oled_cmd(63);        /* row window */
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) oled_data(fb[y][x]);
}

int main(void) {
    uart_rx_init(); spi_init(); i2c_init();
    oled_cmd(0xAF);                                   /* display on */
    puts_("ready: send t to read the sensor\n");
    for (;;) {
        int c = uart_getc();
        if (c < 0) { __asm volatile ("wfi"); continue; }   /* sleep until the next interrupt */
        if (c != 't') continue;
        uint8_t b[2];
        if (i2c_read_reg(TMP105, 0, b, 2)) { puts_("i2c error\n"); continue; }
        int16_t raw = (int16_t)(b[0] << 8 | b[1]);    /* left-justified, 1/256 degree per bit */
        int tenths = raw * 10 / 256;
        char s[8]; int n = 0, v = tenths < 0 ? -tenths : tenths;
        if (v >= 1000) s[n++] = '0' + v / 1000;
        if (v >= 100) s[n++] = '0' + v / 100 % 10;
        s[n++] = '0' + v / 10 % 10;
        s[n++] = '.'; s[n++] = '0' + v % 10; s[n++] = 'C'; s[n] = 0;
        puts_("raw 0x"); puthex((uint16_t)raw); puts_(" -> "); puts_(s); puts_("\n");
        draw(s);
    }
}
