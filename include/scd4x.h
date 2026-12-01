/*
 * scd4x.h — Sensirion SCD4x (SCD40, SCD41, SCD43) CO2 sensor, MCU-independent.
 * https://github.com/BatteryJuice4/scd4x-driver — MIT licence.
 *
 * Written from the SCD4x datasheet (Sensirion, Version 1.7, April 2025). The sensor is at
 * I2C address 0x62 (Section 3.2) and takes 16-bit commands (Table 9). Data words are 16
 * bits, each followed by a CRC-8 (polynomial 0x31, init 0xFF, Section 3.12). After a
 * command the sensor needs its "max. command duration" (Table 9) before the next one or
 * before its answer can be read.
 *
 * The long waits (500 ms to stop a periodic measurement, 5 s for a single shot) are NOT
 * done by the driver: it returns at once and gives the time to wait, so a caller with a
 * user interface can use a timer instead of blocking. The driver only waits the 1 ms a
 * read command needs before its answer.
 *
 * Results: CO2 in ppm, temperature in milli-degrees, humidity in milli-percent (Section
 * 3.6.2). Periodic mode draws about 15 mA on average at 3.3 V and the sensor peaks at up to
 * 205 mA (Table 4): stop it, or power it down (SCD41/43), whenever nobody looks.
 *
 * UNTESTED ON HARDWARE: verified against the datasheet with a host unit test only.
 */
#ifndef SCD4X_H
#define SCD4X_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCD4X_ADDR 0x62u

/* Commands (Table 9). */
#define SCD4X_CMD_START_PERIODIC   0x21B1u
#define SCD4X_CMD_READ_MEASUREMENT 0xEC05u
#define SCD4X_CMD_STOP_PERIODIC    0x3F86u
#define SCD4X_CMD_AMBIENT_PRESSURE 0xE000u
#define SCD4X_CMD_START_LOW_POWER  0x21ACu
#define SCD4X_CMD_DATA_READY       0xE4B8u
#define SCD4X_CMD_SERIAL           0x3682u
#define SCD4X_CMD_REINIT           0x3646u
#define SCD4X_CMD_SINGLE_SHOT      0x219Du /* SCD41/43 */
#define SCD4X_CMD_POWER_DOWN       0x36E0u /* SCD41/43 */
#define SCD4X_CMD_WAKE_UP          0x36F6u /* SCD41/43 */

/* Waits after a command, in milliseconds (Table 9; power-up: Table 7). */
#define SCD4X_POWER_UP_MS     30u   /* after power is applied */
#define SCD4X_STOP_MS         500u  /* after stop_periodic_measurement */
#define SCD4X_WAKE_MS         30u   /* after wake_up */
#define SCD4X_SINGLE_SHOT_MS  5000u /* after measure_single_shot */
#define SCD4X_PERIOD_MS       5000u /* periodic mode: one result each 5 s */
#define SCD4X_LOW_POWER_PERIOD_MS 30000u

enum {
    SCD4X_OK = 0,
    SCD4X_E_BUS = -1, /* the I2C callback failed (no sensor, or no data yet: a NACK) */
    SCD4X_E_CRC = -2,
    SCD4X_E_ARG = -3,
};

typedef struct {
    void *ctx;
    /* One I2C transaction to 7-bit `addr`: write tx[0..ntx) if ntx > 0, then read
     * rx[0..nrx) if nrx > 0, then STOP. The driver uses write-only and read-only
     * transactions. Return 0 on success, negative on a NACK or timeout. */
    int (*xfer)(void *ctx, uint8_t addr, const uint8_t *tx, size_t ntx, uint8_t *rx, size_t nrx);
    /* Wait at least `us` microseconds (the driver waits 1 ms only). */
    void (*delay_us)(void *ctx, unsigned us);
} scd4x_bus_t;

typedef struct {
    const scd4x_bus_t *bus;
} scd4x_t;

typedef struct {
    uint16_t co2_ppm;
    int32_t t_mdeg_c;
    int32_t rh_mpct;
} scd4x_reading_t;

/* CRC-8 (Section 3.12): CRC(0xBE, 0xEF) = 0x92. */
uint8_t scd4x_crc(const uint8_t *data, size_t len);

/* Sends a command with no data (start/stop, single shot, power down, ...). Wait the time
 * above before the next command. */
int scd4x_command(scd4x_t *dev, uint16_t cmd);
/* wake_up: the sensor does not acknowledge it (Section 3.11.4), so a NACK is not an error
 * here; read the serial number after SCD4X_WAKE_MS to check it is awake. */
int scd4x_wake_up(scd4x_t *dev);

/* The 48-bit serial number (idle only). */
int scd4x_serial(scd4x_t *dev, uint64_t *serial);
/* Whether a measurement waits to be read (Section 3.9.2: the low 11 bits of the word). */
int scd4x_data_ready(scd4x_t *dev, bool *ready);
/* Reads the measurement (which empties the sensor's buffer: once per result). */
int scd4x_read(scd4x_t *dev, scd4x_reading_t *out);
/* Ambient pressure for the CO2 compensation, in pascals (Section 3.7.5); allowed while
 * measuring, so a pressure sensor nearby can keep it up to date. */
int scd4x_set_ambient_pressure(scd4x_t *dev, uint32_t pa);

#ifdef __cplusplus
}
#endif

#endif
