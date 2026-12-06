#include <stdio.h>
#include <initializer_list>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "hardware/spi.h"
#include "hardware/pwm.h"
#include "hardware/pio.h"
#include "ws2812.pio.h"
#include "backend.hpp"   // Wi-Fi + sending readings to the backend

// ---- Pins (Joy-it RB-P-XPLR) ----
#define LED_PIN     1    // 4 RGB LEDs (one data pin)
#define NUM_LEDS    4
#define BUZZER_PIN  27
#define TFT_CS      17
#define TFT_DC      3
#define TFT_RES     6
#define TFT_BL      2
#define TFT_SCK     18
#define TFT_MOSI    19

// ---- Settings ----
#define TEMP_LIMIT      30       // alarm only when the temperature is ABOVE this
#define BLINK_MS        300      // each LED/buzzer on or off step
#define BURST_MS        3000     // blink and beep for 3 seconds
#define PAUSE_MS        3000     // then take a break (change for a longer or shorter break)
#define ALARM_TOTAL_MS  600000   // stop completely after 10 minutes
#define TFT_BGR         0        // set to 1 if red and blue look swapped on the screen
#define TFT_FLIP        0        // set to 1 if the screen picture is upside down

static const uint16_t BLACK = 0x0000, WHITE = 0xFFFF, RED = 0xF800, GREEN = 0x07E0;

// ---------------- Tiny 5x7 font (only the characters we use) ----------------
struct Glyph { char c; uint8_t d[5]; };
static const Glyph font[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00}}, {'-', {0x08,0x08,0x08,0x08,0x08}},
    {'0', {0x3E,0x51,0x49,0x45,0x3E}}, {'1', {0x00,0x42,0x7F,0x40,0x00}},
    {'2', {0x42,0x61,0x51,0x49,0x46}}, {'3', {0x21,0x41,0x45,0x4B,0x31}},
    {'4', {0x18,0x14,0x12,0x7F,0x10}}, {'5', {0x27,0x45,0x45,0x45,0x39}},
    {'6', {0x3C,0x4A,0x49,0x49,0x30}}, {'7', {0x01,0x71,0x09,0x05,0x03}},
    {'8', {0x36,0x49,0x49,0x49,0x36}}, {'9', {0x06,0x49,0x49,0x29,0x1E}},
    {'A', {0x7E,0x11,0x11,0x11,0x7E}}, {'C', {0x3E,0x41,0x41,0x41,0x22}},
    {'E', {0x7F,0x49,0x49,0x49,0x41}}, {'K', {0x7F,0x08,0x14,0x22,0x41}},
    {'L', {0x7F,0x40,0x40,0x40,0x40}}, {'M', {0x7F,0x02,0x0C,0x02,0x7F}},
    {'O', {0x3E,0x41,0x41,0x41,0x3E}}, {'P', {0x7F,0x09,0x09,0x09,0x06}},
    {'R', {0x7F,0x09,0x19,0x29,0x46}}, {'T', {0x01,0x01,0x7F,0x01,0x01}},
};
static const uint8_t blank_glyph[5] = {0, 0, 0, 0, 0};
static const uint8_t *glyph(char c)
{
    for (const Glyph &g : font) if (g.c == c) return g.d;
    return blank_glyph;
}

// ---------------- ST7735 TFT driver ----------------
static void tft_cmd(uint8_t c, std::initializer_list<uint8_t> args = {})
{
    gpio_put(TFT_DC, 0);
    gpio_put(TFT_CS, 0);
    spi_write_blocking(spi0, &c, 1);
    if (args.size() > 0) {
        gpio_put(TFT_DC, 1);
        for (uint8_t a : args) spi_write_blocking(spi0, &a, 1);
    }
    gpio_put(TFT_CS, 1);
}

static void tft_window(int x0, int y0, int x1, int y1)
{
    tft_cmd(0x2A, {0x00, (uint8_t)x0, 0x00, (uint8_t)x1});
    tft_cmd(0x2B, {0x00, (uint8_t)y0, 0x00, (uint8_t)y1});
    tft_cmd(0x2C);
}

static void tft_init()
{
    spi_init(spi0, 8 * 1000 * 1000);
    gpio_set_function(TFT_SCK, GPIO_FUNC_SPI);
    gpio_set_function(TFT_MOSI, GPIO_FUNC_SPI);
    for (int p : {TFT_CS, TFT_DC, TFT_RES, TFT_BL}) {
        gpio_init(p);
        gpio_set_dir(p, GPIO_OUT);
    }
    gpio_put(TFT_CS, 1);

    gpio_put(TFT_RES, 0); sleep_ms(50);
    gpio_put(TFT_RES, 1); sleep_ms(50);

    tft_cmd(0x01); sleep_ms(150);
    tft_cmd(0x11); sleep_ms(500);
    tft_cmd(0xB1, {0x01, 0x2C, 0x2D});
    tft_cmd(0xB2, {0x01, 0x2C, 0x2D});
    tft_cmd(0xB3, {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D});
    tft_cmd(0xB4, {0x07});
    tft_cmd(0xC0, {0xA2, 0x02, 0x84});
    tft_cmd(0xC1, {0xC5});
    tft_cmd(0xC2, {0x0A, 0x00});
    tft_cmd(0xC3, {0x8A, 0x2A});
    tft_cmd(0xC4, {0x8A, 0xEE});
    tft_cmd(0xC5, {0x0E});
    tft_cmd(0x20);
    tft_cmd(0x3A, {0x05});
    tft_cmd(0xE0, {0x02,0x1c,0x07,0x12,0x37,0x32,0x29,0x2d,0x29,0x25,0x2B,0x39,0x00,0x01,0x03,0x10});
    tft_cmd(0xE1, {0x03,0x1d,0x07,0x06,0x2E,0x2C,0x29,0x2D,0x2E,0x2E,0x37,0x3F,0x00,0x00,0x02,0x10});
    tft_cmd(0x13); sleep_ms(10);
    tft_cmd(0x29); sleep_ms(100);

    uint8_t color = TFT_BGR ? 0x08 : 0x00;
    uint8_t madctl = TFT_FLIP ? (0x40 | 0x20) : (0x80 | 0x20);
    tft_cmd(0x36, {(uint8_t)(madctl | color)});

    gpio_put(TFT_BL, 1);
}

static void tft_fill(uint16_t color)
{
    tft_window(0, 0, 159, 127);
    uint8_t buf[64];
    for (int i = 0; i < 32; i++) { buf[2 * i] = color >> 8; buf[2 * i + 1] = color & 0xFF; }
    gpio_put(TFT_DC, 1);
    gpio_put(TFT_CS, 0);
    for (int i = 0; i < 160 * 128 / 32; i++) spi_write_blocking(spi0, buf, 64);
    gpio_put(TFT_CS, 1);
}

static void draw_char(int x, int y, char ch, uint16_t fg, uint16_t bg, int s)
{
    static uint8_t buf[6 * 8 * 3 * 3 * 2];
    const uint8_t *g = glyph(ch);
    int w = 6 * s, h = 8 * s, idx = 0;
    for (int row = 0; row < h; row++) {
        for (int col = 0; col < w; col++) {
            int gc = col / s, gr = row / s;
            bool on = (gc < 5) && ((g[gc] >> gr) & 1);
            uint16_t c = on ? fg : bg;
            buf[idx++] = c >> 8;
            buf[idx++] = c & 0xFF;
        }
    }
    tft_window(x, y, x + w - 1, y + h - 1);
    gpio_put(TFT_DC, 1);
    gpio_put(TFT_CS, 0);
    spi_write_blocking(spi0, buf, idx);
    gpio_put(TFT_CS, 1);
}

static void draw_text(int x, int y, const char *str, uint16_t fg, uint16_t bg, int s)
{
    while (*str) { draw_char(x, y, *str, fg, bg, s); x += 6 * s; str++; }
}

// ---------------- Buzzer (PWM tone) ----------------
static void buzzer_init()
{
    gpio_set_function(BUZZER_PIN, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(BUZZER_PIN);
    pwm_set_clkdiv(slice, 125.0f);
    pwm_set_wrap(slice, 499);
    pwm_set_gpio_level(BUZZER_PIN, 0);
    pwm_set_enabled(slice, true);
}
static void buzzer(bool on) { pwm_set_gpio_level(BUZZER_PIN, on ? 250 : 0); }

// ---------------- RGB LEDs (WS2812 type, via PIO) ----------------
static PIO led_pio = pio0;
static int led_sm = 0;

static void leds_init()
{
    uint offset = pio_add_program(led_pio, &ws2812_program);
    ws2812_program_init(led_pio, led_sm, offset, LED_PIN, 800000, false);
}
static void leds_all(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t grb = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b;
    for (int i = 0; i < NUM_LEDS; i++) pio_sm_put_blocking(led_pio, led_sm, grb << 8u);
}

// ---------------- Terminal input ----------------
static char line_buf[16];
static int line_len = 0;

static void prompt() { printf("Enter temperature (0-99): "); }

// Returns true when a new valid temperature was typed (and stores it in 'temp')
static bool read_temperature(int &temp)
{
    bool got = false;
    int c;
    while ((c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
        if (c == '\r' || c == '\n') {
            printf("\n");
            line_buf[line_len] = 0;
            if (line_len > 0) {
                int v;
                if (sscanf(line_buf, "%d", &v) == 1 && v >= 0 && v <= 99) {
                    temp = v;
                    got = true;
                    if (v > TEMP_LIMIT) printf("%d C is ABOVE %d: buzzer and LEDs ON\n", v, TEMP_LIMIT);
                    else                printf("%d C is OK: buzzer and LEDs OFF\n", v);
                } else {
                    printf("Please type a number from 0 to 99.\n");
                }
            }
            line_len = 0;
            prompt();
        } else if (c == 8 || c == 127) {              // backspace
            if (line_len > 0) { line_len--; printf("\b \b"); }
        } else if (line_len < (int)sizeof(line_buf) - 1) {
            line_buf[line_len++] = (char)c;
            putchar(c);
        }
    }
    return got;
}

static void show_temp(int temp)
{
    char line[16];
    snprintf(line, sizeof line, "%2d C", temp);
    draw_text(10, 40, line, WHITE, BLACK, 3);
    if (temp > TEMP_LIMIT) draw_text(10, 90, "ALERT", RED, BLACK, 3);
    else                   draw_text(10, 90, "OK   ", GREEN, BLACK, 3);
}

// ---------------- Main ----------------
int main()
{
    stdio_init_all();
    buzzer_init();
    leds_init();
    tft_init();

    tft_fill(BLACK);
    draw_text(10, 10, "TEMP", WHITE, BLACK, 2);
    draw_text(10, 40, "-- C", WHITE, BLACK, 3);

    // Startup test: blue LEDs and a short beep
    leds_all(0, 0, 60);
    buzzer(true);
    sleep_ms(300);
    buzzer(false);
    leds_all(0, 0, 0);

    int temp = 0;
    bool alarm_running = false;
    bool output_on = false;
    bool was_connected = false;
    absolute_time_t alarm_start = get_absolute_time();

    // Connect to Wi-Fi (settings are in include/secrets.h).
    // If it fails, everything still works, only nothing is sent.
    backend_connect_wifi();

    prompt();

    while (true) {
        // Show the question again whenever a terminal connects
        bool connected = stdio_usb_connected();
        if (connected && !was_connected) { printf("\n"); prompt(); }
        was_connected = connected;

        // A new temperature was typed
        if (read_temperature(temp)) {
            show_temp(temp);
            backend_send_temperature(temp);   // POST the new value to the backend
            alarm_running = temp > TEMP_LIMIT;
            alarm_start = get_absolute_time();   // the 10 minutes start now
            output_on = false;
            leds_all(0, 0, 0);
            buzzer(false);
        }

        // Alarm pattern: burst, break, burst, break ... until 10 minutes pass
        if (alarm_running) {
            int64_t elapsed = absolute_time_diff_us(alarm_start, get_absolute_time()) / 1000;
            bool want_on = false;

            if (elapsed >= ALARM_TOTAL_MS) {
                alarm_running = false;
                printf("\nAlarm finished after %d minutes.\n", ALARM_TOTAL_MS / 60000);
                prompt();
            } else {
                int64_t pos = elapsed % (BURST_MS + PAUSE_MS);
                if (pos < BURST_MS) want_on = ((pos / BLINK_MS) % 2) == 0;
            }

            if (want_on != output_on) {
                output_on = want_on;
                leds_all(output_on ? 120 : 0, 0, 0);
                buzzer(output_on);
            }
        }

        sleep_ms(20);
    }
}
