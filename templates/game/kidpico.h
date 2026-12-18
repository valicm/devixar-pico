// kidpico.h — the Byte Quest game kit for the Raspberry Pi Pico.
// A 128x64 OLED screen, 5 buttons and a buzzer, with simple commands.
// The Byte Quest simulator has exactly the same commands, so your code
// works in the browser AND on the real Pico.
//
// Wiring (see the Setup page):
//   OLED (SSD1306, I2C)  SDA -> GP4   SCL -> GP5   VCC -> 3V3   GND -> GND
//   Buttons (other leg to GND)  LEFT GP14  RIGHT GP15  UP GP16  DOWN GP17  A GP18
//   Passive buzzer  + -> GP20   - -> GND
#ifndef KIDPICO_H
#define KIDPICO_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

#define SCREEN_W 128
#define SCREEN_H 64

#define BTN_LEFT  14
#define BTN_RIGHT 15
#define BTN_UP    16
#define BTN_DOWN  17
#define BTN_A     18

// Call this once, at the start of main(). It wakes up everything.
void kid_init(void);

// Drawing happens in memory first. display_show() sends it to the screen.
void display_clear(void);
void display_pixel(int x, int y, bool on);
void display_rect(int x, int y, int w, int h, bool on);    // filled box
void display_frame(int x, int y, int w, int h, bool on);   // box outline
void display_line(int x0, int y0, int x1, int y1, bool on);
void display_circle(int x, int y, int r, bool on);         // filled circle
void display_text(int x, int y, const char *text);         // 6x8 pixels per letter
void display_text_big(int x, int y, const char *text);     // 12x16 pixels per letter
void display_number(int x, int y, int n);
void display_show(void);

// true while the button is held down
bool button_down(int button);
// true only once per press (good for menus and jumping)
bool button_pressed(int button);

// Play a note: frequency in Hz (440 = A), for ms milliseconds. Waits until done.
void buzzer_tone(int freq, int ms);

#endif
