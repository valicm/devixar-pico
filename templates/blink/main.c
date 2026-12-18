// Blink: the Pico's "Hello, world!".
// The LED turns on and off, and each blink sends a line to the computer:
// run the "serial" task (Alt+Shift+F10) to see them.
#include <stdio.h>
#include "pico/stdlib.h"

#ifdef PICO_DEFAULT_LED_PIN
#define LED_PIN PICO_DEFAULT_LED_PIN
#else
// Pico W and Pico 2 W: the LED on the board is wired to the Wi-Fi chip,
// so connect an LED (with a 330 ohm resistor) to GP15 and GND instead.
#define LED_PIN 15
#endif

int main(void) {
    stdio_init_all();
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);

    int count = 0;
    while (true) {
        gpio_put(LED_PIN, 1);
        sleep_ms(250);
        gpio_put(LED_PIN, 0);
        sleep_ms(250);
        count++;
        printf("Blink number %d\n", count);
    }
}
