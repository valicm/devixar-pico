// envhat.h — the Byte Quest sensor kit for the Waveshare Environment Sensor HAT,
// used with a Raspberry Pi Pico. The Byte Quest simulator has exactly the same
// commands, so your code works in the browser AND on the real board.
//
// Wiring: the HAT's small 4-pin header -> Pico (4 jumper wires)
//   3V3 -> 3V3(OUT), pin 36     GND -> GND, pin 38
//   SDA -> GP4, pin 6           SCL -> GP5, pin 7
// These are the same two I2C wires as the OLED screen of kidpico.h: they share them.
// Never connect 5 V to the HAT's 3V3 pin.
//
// The chips on the HAT and their I2C addresses:
//   0x29 TSL25911 light   0x53 LTR390 UV   0x59 SGP40 air (VOC)
//   0x68 ICM20948 motion  0x76 BME280 temperature, humidity and pressure
#ifndef ENVHAT_H
#define ENVHAT_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

// ---- Talk to any I2C chip yourself ----
bool chip_found(int address);                       // true if a chip answers at this address
int  chip_read(int address, int reg);               // read one register (0-255), or -1 if no answer
bool chip_write(int address, int reg, int value);   // write one register; false if no answer

// ---- The sensor board ----
bool  env_init(void);          // wake up the five sensors; true if all of them answered
float env_temperature(void);   // degrees C
float env_humidity(void);      // % (0-100)
float env_pressure(void);      // hPa (about 1013 at sea level)
float env_light(void);         // lux (dark room under 10, sunshine over 10000)
float env_uv(void);            // UV index (0 indoors, 3 or more = sunscreen)
int   env_air(void);           // air quality index: 100 = normal, higher = worse.
                               // 0 for about the first minute, while it learns the room.
                               // Call it about once a second for the best results.
float env_tilt_x(void);        // -1 (tilted left) ... 0 (level) ... 1 (tilted right)
float env_tilt_y(void);        // -1 (tilted away from you) ... 1 (towards you)

// A sensor that doesn't answer gives NAN (printed as "nan"): check the wires.

#endif
