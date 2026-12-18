// envhat.c — drivers for the five chips on the Waveshare Environment Sensor HAT.
// Register numbers and formulas come from each chip's datasheet.
// You don't need to read this to use the kit, but it's here if you're curious!
#include "envhat.h"
#include <math.h>
#include "hardware/i2c.h"
#include "sensirion_gas_index_algorithm.h"

#define ENV_I2C     i2c0
#define ENV_SDA     4
#define ENV_SCL     5
#define TIMEOUT_US  5000

#define ADDR_LIGHT  0x29   // TSL25911
#define ADDR_UV     0x53   // LTR390-UV-1
#define ADDR_AIR    0x59   // SGP40
#define ADDR_MOTION 0x68   // ICM-20948
#define ADDR_BME    0x76   // BME280

/* ------------------------------------------------------------------ I2C */
static bool bus_ready;

static void bus_init(void) {
    if (bus_ready) return;
    i2c_init(ENV_I2C, 400 * 1000);
    gpio_set_function(ENV_SDA, GPIO_FUNC_I2C);
    gpio_set_function(ENV_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(ENV_SDA);   // the HAT has its own 10k pull-ups too
    gpio_pull_up(ENV_SCL);
    bus_ready = true;
}

static bool write_bytes(uint8_t addr, const uint8_t *buf, size_t n) {
    return i2c_write_timeout_us(ENV_I2C, addr, buf, n, false, TIMEOUT_US) == (int)n;
}

static bool read_bytes(uint8_t addr, uint8_t *buf, size_t n) {
    return i2c_read_timeout_us(ENV_I2C, addr, buf, n, false, TIMEOUT_US) == (int)n;
}

static bool read_regs(uint8_t addr, uint8_t reg, uint8_t *buf, size_t n) {
    if (i2c_write_timeout_us(ENV_I2C, addr, &reg, 1, true, TIMEOUT_US) != 1) return false;
    return read_bytes(addr, buf, n);
}

static bool write_reg(uint8_t addr, uint8_t reg, uint8_t value) {
    uint8_t b[2] = {reg, value};
    return write_bytes(addr, b, 2);
}

bool chip_found(int address) {
    if (address < 0x08 || address > 0x77) return false;   // reserved addresses
    bus_init();
    uint8_t b;
    if (read_bytes((uint8_t)address, &b, 1)) return true;
    // Some chips (like the SGP40) only answer a read when they have data ready,
    // so also try a harmless one-byte write.
    b = 0;
    return write_bytes((uint8_t)address, &b, 1);
}

int chip_read(int address, int reg) {
    if (address < 0 || address > 0x7F || reg < 0 || reg > 0xFF) return -1;
    bus_init();
    uint8_t v;
    return read_regs((uint8_t)address, (uint8_t)reg, &v, 1) ? v : -1;
}

bool chip_write(int address, int reg, int value) {
    if (address < 0 || address > 0x7F || reg < 0 || reg > 0xFF || value < 0 || value > 0xFF) return false;
    bus_init();
    return write_reg((uint8_t)address, (uint8_t)reg, (uint8_t)value);
}

/* ------------------------------------------------------------------ BME280: temperature, humidity, pressure */
static bool bme_ok;
static struct {
    uint16_t T1; int16_t T2, T3;
    uint16_t P1; int16_t P2, P3, P4, P5, P6, P7, P8, P9;
    uint8_t H1, H3; int16_t H2, H4, H5; int8_t H6;
} cal;

static bool bme_init(void) {
    uint8_t id = 0;
    if (!read_regs(ADDR_BME, 0xD0, &id, 1) || id != 0x60) return false;
    write_reg(ADDR_BME, 0xE0, 0xB6);                       // soft reset
    sleep_ms(3);
    uint8_t st = 1;
    for (int i = 0; i < 20 && (st & 1); i++) {             // wait until the calibration is loaded
        sleep_ms(2);
        if (!read_regs(ADDR_BME, 0xF3, &st, 1)) return false;
    }
    uint8_t c[26], h[7];                                   // factory calibration numbers
    if (!read_regs(ADDR_BME, 0x88, c, 26) || !read_regs(ADDR_BME, 0xE1, h, 7)) return false;
    cal.T1 = (uint16_t)(c[0] | c[1] << 8);
    cal.T2 = (int16_t)(c[2] | c[3] << 8);
    cal.T3 = (int16_t)(c[4] | c[5] << 8);
    cal.P1 = (uint16_t)(c[6] | c[7] << 8);
    cal.P2 = (int16_t)(c[8] | c[9] << 8);
    cal.P3 = (int16_t)(c[10] | c[11] << 8);
    cal.P4 = (int16_t)(c[12] | c[13] << 8);
    cal.P5 = (int16_t)(c[14] | c[15] << 8);
    cal.P6 = (int16_t)(c[16] | c[17] << 8);
    cal.P7 = (int16_t)(c[18] | c[19] << 8);
    cal.P8 = (int16_t)(c[20] | c[21] << 8);
    cal.P9 = (int16_t)(c[22] | c[23] << 8);
    cal.H1 = c[25];
    cal.H2 = (int16_t)(h[0] | h[1] << 8);
    cal.H3 = h[2];
    cal.H4 = (int16_t)((int16_t)(int8_t)h[3] * 16 | (h[4] & 0x0F));
    cal.H5 = (int16_t)((int16_t)(int8_t)h[5] * 16 | (h[4] >> 4));
    cal.H6 = (int8_t)h[6];
    write_reg(ADDR_BME, 0xF2, 0x01);   // humidity: 1x oversampling (must come before 0xF4)
    write_reg(ADDR_BME, 0xF5, 0x00);   // measure again after 0.5 ms, no filter
    write_reg(ADDR_BME, 0xF4, 0x27);   // temperature 1x, pressure 1x, normal (continuous) mode
    sleep_ms(10);                      // the first measurement
    return true;
}

// Reads all three at once. The formulas are the ones from the BME280 datasheet.
static bool bme_read(float *t, float *p, float *rh) {
    uint8_t d[8];
    if (!bme_ok || !read_regs(ADDR_BME, 0xF7, d, 8)) return false;
    int32_t adc_p = (int32_t)d[0] << 12 | (int32_t)d[1] << 4 | d[2] >> 4;
    int32_t adc_t = (int32_t)d[3] << 12 | (int32_t)d[4] << 4 | d[5] >> 4;
    int32_t adc_h = (int32_t)d[6] << 8 | d[7];

    int32_t v1 = ((((adc_t >> 3) - ((int32_t)cal.T1 << 1))) * cal.T2) >> 11;
    int32_t v2 = (((((adc_t >> 4) - (int32_t)cal.T1) * ((adc_t >> 4) - (int32_t)cal.T1)) >> 12) * cal.T3) >> 14;
    int32_t t_fine = v1 + v2;
    if (t) *t = (float)((t_fine * 5 + 128) >> 8) / 100.0f;

    if (p) {
        int64_t a = (int64_t)t_fine - 128000;
        int64_t b = a * a * cal.P6;
        b += (a * cal.P5) << 17;
        b += (int64_t)cal.P4 << 35;
        a = ((a * a * cal.P3) >> 8) + ((a * cal.P2) << 12);
        a = (((int64_t)1 << 47) + a) * cal.P1 >> 33;
        if (a == 0) {
            *p = NAN;
        } else {
            int64_t q = 1048576 - adc_p;
            q = (((q << 31) - b) * 3125) / a;
            int64_t c1 = ((int64_t)cal.P9 * (q >> 13) * (q >> 13)) >> 25;
            int64_t c2 = ((int64_t)cal.P8 * q) >> 19;
            q = ((q + c1 + c2) >> 8) + ((int64_t)cal.P7 << 4);   // Pa * 256
            *p = (float)q / 256.0f / 100.0f;                    // hPa
        }
    }

    if (rh) {
        int32_t v = t_fine - 76800;
        v = (((((adc_h << 14) - ((int32_t)cal.H4 << 20) - ((int32_t)cal.H5 * v)) + 16384) >> 15) *
             (((((((v * (int32_t)cal.H6) >> 10) * (((v * (int32_t)cal.H3) >> 11) + 32768)) >> 10) + 2097152) *
               (int32_t)cal.H2 + 8192) >> 14));
        v = v - (((((v >> 15) * (v >> 15)) >> 7) * (int32_t)cal.H1) >> 4);
        if (v < 0) v = 0;
        if (v > 419430400) v = 419430400;
        *rh = (float)(v >> 12) / 1024.0f;
    }
    return true;
}

float env_temperature(void) { float t; return bme_read(&t, NULL, NULL) ? t : NAN; }
float env_pressure(void)    { float p; return bme_read(NULL, &p, NULL) ? p : NAN; }
float env_humidity(void)    { float h; return bme_read(NULL, NULL, &h) ? h : NAN; }

/* ------------------------------------------------------------------ TSL25911: light */
#define TSL_CMD 0xA0                     // every register number needs these "command" bits
static bool tsl_ok;
static int tsl_gain = 1;                 // 0 = 1x, 1 = 25x, 2 = 428x, 3 = 9876x
static const float TSL_GAINS[4] = {1.0f, 25.0f, 428.0f, 9876.0f};
static float tsl_lux;

static void tsl_start(void) {
    write_reg(ADDR_LIGHT, TSL_CMD | 0x00, 0x01);                       // power on, ADC off
    write_reg(ADDR_LIGHT, TSL_CMD | 0x01, (uint8_t)(tsl_gain << 4));   // gain, 100 ms
    write_reg(ADDR_LIGHT, TSL_CMD | 0x00, 0x03);                       // power on, ADC on
}

static bool tsl_init(void) {
    uint8_t id = 0;
    if (!read_regs(ADDR_LIGHT, TSL_CMD | 0x12, &id, 1) || id != 0x50) return false;
    tsl_start();
    return true;
}

float env_light(void) {
    if (!tsl_ok) return NAN;
    uint8_t st, d[4];
    if (!read_regs(ADDR_LIGHT, TSL_CMD | 0x13, &st, 1)) return NAN;
    if (!(st & 0x01)) return tsl_lux;                       // no new measurement yet
    if (!read_regs(ADDR_LIGHT, TSL_CMD | 0x14, d, 4)) return NAN;
    float full = (float)(d[0] | d[1] << 8);                 // visible + infrared
    float ir = (float)(d[2] | d[3] << 8);                   // infrared only
    if (full >= 36000 && tsl_gain > 0) { tsl_gain--; tsl_start(); return tsl_lux; }   // too bright: less gain, measure again
    float cpl = 100.0f * TSL_GAINS[tsl_gain] / 408.0f;      // counts per lux (100 ms, this gain)
    if (full <= 0) tsl_lux = 0;
    else tsl_lux = fmaxf(0.0f, (full - ir) * (1.0f - ir / full) / cpl);
    if (full < 200 && tsl_gain < 3) { tsl_gain++; tsl_start(); }                       // too dark: more gain next time
    return tsl_lux;
}

/* ------------------------------------------------------------------ LTR390: UV */
static bool uv_ok;
static float uv_index;

static bool uv_init(void) {
    uint8_t id = 0;
    if (!read_regs(ADDR_UV, 0x06, &id, 1) || (id >> 4) != 0xB) return false;
    write_reg(ADDR_UV, 0x04, 0x04);   // 20-bit, a new measurement every 500 ms
    write_reg(ADDR_UV, 0x05, 0x04);   // gain 18
    write_reg(ADDR_UV, 0x00, 0x0A);   // UV mode, on
    return true;
}

float env_uv(void) {
    if (!uv_ok) return NAN;
    uint8_t st, d[3];
    if (!read_regs(ADDR_UV, 0x07, &st, 1)) return NAN;
    if (st & 0x08) {                  // new data
        if (!read_regs(ADDR_UV, 0x10, d, 3)) return NAN;
        uint32_t raw = ((uint32_t)(d[2] & 0x0F) << 16) | (uint32_t)d[1] << 8 | d[0];
        uv_index = (float)raw / 2300.0f;   // 2300 counts per UV index at gain 18, 20-bit
    }
    return uv_index;
}

/* ------------------------------------------------------------------ SGP40: air quality */
static bool air_ok;
static GasIndexAlgorithmParams voc;
static int32_t air_index;
static uint32_t air_last_ms;
static bool air_started;

static uint8_t crc8(const uint8_t *d, int n) {     // Sensirion's CRC: polynomial 0x31, start 0xFF
    uint8_t crc = 0xFF;
    for (int i = 0; i < n; i++) {
        crc ^= d[i];
        for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)(crc << 1 ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

// One raw reading, corrected for humidity and temperature. -1 on failure.
static int32_t sgp_raw(void) {
    float t = 25.0f, rh = 50.0f;
    bme_read(&t, NULL, &rh);
    if (isnan(t) || isnan(rh)) { t = 25.0f; rh = 50.0f; }
    uint16_t rh_ticks = (uint16_t)(fminf(fmaxf(rh, 0.0f), 100.0f) * 65535.0f / 100.0f);
    uint16_t t_ticks = (uint16_t)((fminf(fmaxf(t, -45.0f), 130.0f) + 45.0f) * 65535.0f / 175.0f);
    uint8_t cmd[8] = {0x26, 0x0F, (uint8_t)(rh_ticks >> 8), (uint8_t)rh_ticks, 0, (uint8_t)(t_ticks >> 8), (uint8_t)t_ticks, 0};
    cmd[4] = crc8(&cmd[2], 2);
    cmd[7] = crc8(&cmd[5], 2);
    if (!write_bytes(ADDR_AIR, cmd, 8)) return -1;
    sleep_ms(30);
    uint8_t r[3];
    if (!read_bytes(ADDR_AIR, r, 3) || crc8(r, 2) != r[2]) return -1;
    return (int32_t)(r[0] << 8 | r[1]);
}

static bool air_init(void) {
    GasIndexAlgorithm_init(&voc, GasIndexAlgorithm_ALGORITHM_TYPE_VOC);
    if (sgp_raw() < 0) return false;   // also starts heating the sensor
    air_last_ms = to_ms_since_boot(get_absolute_time());
    return true;
}

int env_air(void) {
    if (!air_ok) return 0;
    uint32_t now = to_ms_since_boot(get_absolute_time());
    if (!air_started || now - air_last_ms >= 1000) {   // the algorithm wants one sample per second
        air_started = true;
        air_last_ms = now;
        int32_t raw = sgp_raw();
        if (raw >= 0) GasIndexAlgorithm_process(&voc, raw, &air_index);
    }
    return (int)air_index;
}

/* ------------------------------------------------------------------ ICM-20948: tilt */
static bool motion_ok;

static bool motion_init(void) {
    uint8_t id = 0;
    write_reg(ADDR_MOTION, 0x7F, 0x00);                   // register bank 0
    if (!read_regs(ADDR_MOTION, 0x00, &id, 1) || id != 0xEA) return false;
    write_reg(ADDR_MOTION, 0x06, 0x80);                   // reset
    sleep_ms(20);
    write_reg(ADDR_MOTION, 0x06, 0x01);                   // wake up, best clock
    write_reg(ADDR_MOTION, 0x07, 0x07);                   // accelerometer on, gyroscope off
    write_reg(ADDR_MOTION, 0x7F, 0x20);                   // register bank 2
    write_reg(ADDR_MOTION, 0x14, 0x19);                   // +-2 g, smoothing filter on
    write_reg(ADDR_MOTION, 0x7F, 0x00);                   // back to bank 0
    sleep_ms(10);
    return true;
}

// Gravity along each axis, in g (16384 counts = 1 g at +-2 g).
static bool motion_read(float *ax, float *ay) {
    uint8_t d[6];
    if (!motion_ok || !read_regs(ADDR_MOTION, 0x2D, d, 6)) return false;
    *ax = (float)(int16_t)(d[0] << 8 | d[1]) / 16384.0f;
    *ay = (float)(int16_t)(d[2] << 8 | d[3]) / 16384.0f;
    return true;
}

static float clamp1(float v) { return v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v; }

// If the ball in your game rolls the wrong way, flip the sign here (or in your code).
float env_tilt_x(void) { float x, y; return motion_read(&x, &y) ? clamp1(-x) : NAN; }
float env_tilt_y(void) { float x, y; return motion_read(&x, &y) ? clamp1(y) : NAN; }

/* ------------------------------------------------------------------ start everything */
bool env_init(void) {
    bus_init();
    bme_ok = bme_init();
    tsl_ok = tsl_init();
    uv_ok = uv_init();
    air_ok = air_init();
    motion_ok = motion_init();
    sleep_ms(120);   // let the light sensor finish its first measurement
    if (!(bme_ok && tsl_ok && uv_ok && air_ok && motion_ok)) {
        printf("envhat: no answer from%s%s%s%s%s. Check the wires.\n",
               bme_ok ? "" : " BME280(0x76)", tsl_ok ? "" : " TSL25911(0x29)", uv_ok ? "" : " LTR390(0x53)",
               air_ok ? "" : " SGP40(0x59)", motion_ok ? "" : " ICM20948(0x68)");
        return false;
    }
    return true;
}
