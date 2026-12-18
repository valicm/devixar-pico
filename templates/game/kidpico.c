// kidpico.c — the Byte Quest game kit for the Raspberry Pi Pico.
// You don't need to understand this file to make games, but you can read it:
// it is plain C that talks to the screen (I2C), the buttons (GPIO) and the buzzer (PWM).
#include <string.h>
#include "kidpico.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

#define OLED_I2C   i2c0
#define OLED_ADDR  0x3C
#define OLED_SDA   4
#define OLED_SCL   5
#define BUZZER_PIN 20

// The screen memory: 128 columns x 8 "pages". Each byte is 8 pixels stacked up and down.
static uint8_t fb[SCREEN_W * SCREEN_H / 8];

// 5x7 letters, one byte per column (bit 0 = top). Made from js/font.js.
static const uint8_t FONT[64][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, // space
    {0x00, 0x00, 0x5f, 0x00, 0x00}, // '!'
    {0x00, 0x03, 0x00, 0x03, 0x00}, // '"'
    {0x14, 0x7f, 0x14, 0x7f, 0x14}, // '#'
    {0x24, 0x2a, 0x7f, 0x2a, 0x12}, // '$'
    {0x23, 0x13, 0x08, 0x64, 0x62}, // '%'
    {0x36, 0x49, 0x55, 0x22, 0x50}, // '&'
    {0x00, 0x00, 0x03, 0x00, 0x00}, // '''
    {0x00, 0x1c, 0x22, 0x41, 0x00}, // '('
    {0x00, 0x41, 0x22, 0x1c, 0x00}, // ')'
    {0x14, 0x08, 0x3e, 0x08, 0x14}, // '*'
    {0x08, 0x08, 0x3e, 0x08, 0x08}, // '+'
    {0x00, 0x50, 0x30, 0x00, 0x00}, // ','
    {0x08, 0x08, 0x08, 0x08, 0x08}, // '-'
    {0x00, 0x60, 0x60, 0x00, 0x00}, // '.'
    {0x20, 0x10, 0x08, 0x04, 0x02}, // '/'
    {0x3e, 0x51, 0x49, 0x45, 0x3e}, // '0'
    {0x00, 0x42, 0x7f, 0x40, 0x00}, // '1'
    {0x42, 0x61, 0x51, 0x49, 0x46}, // '2'
    {0x21, 0x41, 0x45, 0x4b, 0x31}, // '3'
    {0x18, 0x14, 0x12, 0x7f, 0x10}, // '4'
    {0x27, 0x45, 0x45, 0x45, 0x39}, // '5'
    {0x3c, 0x4a, 0x49, 0x49, 0x30}, // '6'
    {0x01, 0x71, 0x09, 0x05, 0x03}, // '7'
    {0x36, 0x49, 0x49, 0x49, 0x36}, // '8'
    {0x06, 0x49, 0x49, 0x29, 0x1e}, // '9'
    {0x00, 0x36, 0x36, 0x00, 0x00}, // ':'
    {0x00, 0x56, 0x36, 0x00, 0x00}, // ';'
    {0x08, 0x14, 0x22, 0x41, 0x00}, // '<'
    {0x14, 0x14, 0x14, 0x14, 0x14}, // '='
    {0x00, 0x41, 0x22, 0x14, 0x08}, // '>'
    {0x02, 0x01, 0x51, 0x09, 0x06}, // '?'
    {0x32, 0x49, 0x79, 0x41, 0x3e}, // '@'
    {0x7e, 0x09, 0x09, 0x09, 0x7e}, // 'A'
    {0x7f, 0x49, 0x49, 0x49, 0x36}, // 'B'
    {0x3e, 0x41, 0x41, 0x41, 0x22}, // 'C'
    {0x7f, 0x41, 0x41, 0x22, 0x1c}, // 'D'
    {0x7f, 0x49, 0x49, 0x49, 0x41}, // 'E'
    {0x7f, 0x09, 0x09, 0x09, 0x01}, // 'F'
    {0x3e, 0x41, 0x49, 0x49, 0x7a}, // 'G'
    {0x7f, 0x08, 0x08, 0x08, 0x7f}, // 'H'
    {0x00, 0x41, 0x7f, 0x41, 0x00}, // 'I'
    {0x20, 0x40, 0x41, 0x3f, 0x01}, // 'J'
    {0x7f, 0x08, 0x14, 0x22, 0x41}, // 'K'
    {0x7f, 0x40, 0x40, 0x40, 0x40}, // 'L'
    {0x7f, 0x02, 0x0c, 0x02, 0x7f}, // 'M'
    {0x7f, 0x04, 0x08, 0x10, 0x7f}, // 'N'
    {0x3e, 0x41, 0x41, 0x41, 0x3e}, // 'O'
    {0x7f, 0x09, 0x09, 0x09, 0x06}, // 'P'
    {0x3e, 0x41, 0x51, 0x21, 0x5e}, // 'Q'
    {0x7f, 0x09, 0x19, 0x29, 0x46}, // 'R'
    {0x46, 0x49, 0x49, 0x49, 0x31}, // 'S'
    {0x01, 0x01, 0x7f, 0x01, 0x01}, // 'T'
    {0x3f, 0x40, 0x40, 0x40, 0x3f}, // 'U'
    {0x1f, 0x20, 0x40, 0x20, 0x1f}, // 'V'
    {0x3f, 0x40, 0x38, 0x40, 0x3f}, // 'W'
    {0x63, 0x14, 0x08, 0x14, 0x63}, // 'X'
    {0x07, 0x08, 0x70, 0x08, 0x07}, // 'Y'
    {0x61, 0x51, 0x49, 0x45, 0x43}, // 'Z'
    {0x00, 0x7f, 0x41, 0x41, 0x00}, // '['
    {0x02, 0x04, 0x08, 0x10, 0x20}, // backslash
    {0x00, 0x41, 0x41, 0x7f, 0x00}, // ']'
    {0x04, 0x02, 0x01, 0x02, 0x04}, // '^'
    {0x40, 0x40, 0x40, 0x40, 0x40}, // '_'
};

static void oled_cmd(uint8_t c) {
    uint8_t buf[2] = {0x00, c};
    i2c_write_blocking(OLED_I2C, OLED_ADDR, buf, 2, false);
}

static void oled_init(void) {
    i2c_init(OLED_I2C, 400 * 1000);
    gpio_set_function(OLED_SDA, GPIO_FUNC_I2C);
    gpio_set_function(OLED_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(OLED_SDA);
    gpio_pull_up(OLED_SCL);
    sleep_ms(100);
    static const uint8_t init_seq[] = {
        0xAE,        // display off
        0xD5, 0x80,  // clock
        0xA8, 0x3F,  // 64 rows
        0xD3, 0x00,  // no offset
        0x40,        // start at row 0
        0x8D, 0x14,  // charge pump on
        0x20, 0x00,  // horizontal addressing
        0xA1,        // flip left-right
        0xC8,        // flip up-down
        0xDA, 0x12,  // COM pins for 128x64
        0x81, 0xCF,  // brightness
        0xD9, 0xF1,  // pre-charge
        0xDB, 0x40,  // VCOM level
        0xA4,        // show what's in memory
        0xA6,        // not inverted
        0x2E,        // no scrolling
        0xAF         // display on
    };
    for (size_t i = 0; i < sizeof(init_seq); i++) oled_cmd(init_seq[i]);
}

void kid_init(void) {
    stdio_init_all();
    for (int p = BTN_LEFT; p <= BTN_A; p++) {
        gpio_init(p);
        gpio_set_dir(p, GPIO_IN);
        gpio_pull_up(p);   // not pressed = 1, pressed = 0
    }
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif
    oled_init();
    display_clear();
    display_show();
    srand(time_us_32());
}

void display_clear(void) {
    memset(fb, 0, sizeof(fb));
}

void display_pixel(int x, int y, bool on) {
    if (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) return;
    uint8_t bit = 1 << (y % 8);
    if (on) fb[x + (y / 8) * SCREEN_W] |= bit;
    else    fb[x + (y / 8) * SCREEN_W] &= ~bit;
}

void display_rect(int x, int y, int w, int h, bool on) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            display_pixel(i, j, on);
}

void display_frame(int x, int y, int w, int h, bool on) {
    if (w <= 0 || h <= 0) return;
    for (int i = x; i < x + w; i++) { display_pixel(i, y, on); display_pixel(i, y + h - 1, on); }
    for (int j = y; j < y + h; j++) { display_pixel(x, j, on); display_pixel(x + w - 1, j, on); }
}

void display_line(int x0, int y0, int x1, int y1, bool on) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int e = dx + dy;
    for (int k = 0; k < 1000; k++) {
        display_pixel(x0, y0, on);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

void display_circle(int cx, int cy, int r, bool on) {
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r) display_pixel(cx + x, cy + y, on);
}

static void draw_char(int x, int y, char c, int scale) {
    int code = (unsigned char)c;
    if (code >= 'a' && code <= 'z') code -= 32;
    if (code < 32 || code > 95) code = '?';
    const uint8_t *g = FONT[code - 32];
    for (int cx = 0; cx < 5; cx++)
        for (int cy = 0; cy < 7; cy++)
            if (g[cx] >> cy & 1)
                for (int sx = 0; sx < scale; sx++)
                    for (int sy = 0; sy < scale; sy++)
                        display_pixel(x + cx * scale + sx, y + cy * scale + sy, true);
}

void display_text(int x, int y, const char *text) {
    for (int i = 0; text[i]; i++) draw_char(x + i * 6, y, text[i], 1);
}

void display_text_big(int x, int y, const char *text) {
    for (int i = 0; text[i]; i++) draw_char(x + i * 12, y, text[i], 2);
}

void display_number(int x, int y, int n) {
    char buf[12];
    snprintf(buf, sizeof(buf), "%d", n);
    display_text(x, y, buf);
}

void display_show(void) {
    oled_cmd(0x21); oled_cmd(0); oled_cmd(SCREEN_W - 1);   // all columns
    oled_cmd(0x22); oled_cmd(0); oled_cmd(7);              // all pages
    static uint8_t buf[1 + sizeof(fb)];
    buf[0] = 0x40;                                         // "data follows"
    memcpy(buf + 1, fb, sizeof(fb));
    i2c_write_blocking(OLED_I2C, OLED_ADDR, buf, sizeof(buf), false);
}

bool button_down(int button) {
    return !gpio_get(button);
}

bool button_pressed(int button) {
    static bool was[32];
    bool now = button_down(button);
    bool fresh = now && !was[button];
    was[button] = now;
    return fresh;
}

void buzzer_tone(int freq, int ms) {
    if (freq <= 0) { sleep_ms(ms); return; }
    gpio_set_function(BUZZER_PIN, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(BUZZER_PIN);
    uint32_t clk = clock_get_hz(clk_sys);
    float div = (float)clk / ((float)freq * 65536.0f) + 1.0f;   // keep wrap under 65536
    uint32_t wrap = (uint32_t)((float)clk / div / (float)freq) - 1;
    pwm_set_clkdiv(slice, div);
    pwm_set_wrap(slice, wrap);
    pwm_set_gpio_level(BUZZER_PIN, wrap / 2);                   // half on, half off = loudest
    pwm_set_enabled(slice, true);
    sleep_ms(ms);
    pwm_set_gpio_level(BUZZER_PIN, 0);
    pwm_set_enabled(slice, false);
}
