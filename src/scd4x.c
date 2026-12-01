/*
 * scd4x.c — Sensirion SCD4x driver. https://github.com/BatteryJuice4/scd4x-driver — MIT.
 * Section and table numbers refer to the SCD4x datasheet, Version 1.7 (April 2025).
 */
#include "scd4x.h"

#define READ_WAIT_US 1000u /* "max. command duration" of the read commands (Table 9) */

uint8_t scd4x_crc(const uint8_t *data, size_t len)
{
    uint8_t crc = 0xFF; /* Section 3.12: polynomial 0x31, init 0xFF, no final XOR */
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (uint8_t)(crc & 0x80 ? (crc << 1) ^ 0x31 : crc << 1);
        }
    }
    return crc;
}

static int send(scd4x_t *dev, uint16_t cmd, const uint16_t *args, int nargs)
{
    uint8_t tx[2 + 3 * 1];
    if (nargs > 1) {
        return SCD4X_E_ARG;
    }
    tx[0] = (uint8_t)(cmd >> 8);
    tx[1] = (uint8_t)cmd;
    for (int i = 0; i < nargs; i++) {
        tx[2 + 3 * i] = (uint8_t)(args[i] >> 8);
        tx[3 + 3 * i] = (uint8_t)args[i];
        tx[4 + 3 * i] = scd4x_crc(tx + 2 + 3 * i, 2);
    }
    return dev->bus->xfer(dev->bus->ctx, SCD4X_ADDR, tx, 2 + 3 * (size_t)nargs, NULL, 0) < 0
               ? SCD4X_E_BUS
               : SCD4X_OK;
}

/* A read command: the command, 1 ms, then n CRC-checked words. */
static int read_words(scd4x_t *dev, uint16_t cmd, uint16_t *words, int n)
{
    uint8_t rx[3 * 3];
    if (n > 3) {
        return SCD4X_E_ARG;
    }
    int rc = send(dev, cmd, NULL, 0);
    if (rc != SCD4X_OK) {
        return rc;
    }
    dev->bus->delay_us(dev->bus->ctx, READ_WAIT_US);
    if (dev->bus->xfer(dev->bus->ctx, SCD4X_ADDR, NULL, 0, rx, 3 * (size_t)n) < 0) {
        return SCD4X_E_BUS;
    }
    for (int i = 0; i < n; i++) {
        if (scd4x_crc(rx + 3 * i, 2) != rx[3 * i + 2]) {
            return SCD4X_E_CRC;
        }
        words[i] = (uint16_t)(rx[3 * i] << 8 | rx[3 * i + 1]);
    }
    return SCD4X_OK;
}

int scd4x_command(scd4x_t *dev, uint16_t cmd)
{
    return send(dev, cmd, NULL, 0);
}

int scd4x_wake_up(scd4x_t *dev)
{
    (void)send(dev, SCD4X_CMD_WAKE_UP, NULL, 0); /* never acknowledged (Section 3.11.4) */
    return SCD4X_OK;
}

int scd4x_serial(scd4x_t *dev, uint64_t *serial)
{
    uint16_t w[3];
    int rc = read_words(dev, SCD4X_CMD_SERIAL, w, 3);
    if (rc == SCD4X_OK) {
        *serial = (uint64_t)w[0] << 32 | (uint64_t)w[1] << 16 | w[2];
    }
    return rc;
}

int scd4x_data_ready(scd4x_t *dev, bool *ready)
{
    uint16_t w;
    int rc = read_words(dev, SCD4X_CMD_DATA_READY, &w, 1);
    if (rc == SCD4X_OK) {
        *ready = (w & 0x07FF) != 0; /* Section 3.9.2: the low 11 bits */
    }
    return rc;
}

int scd4x_read(scd4x_t *dev, scd4x_reading_t *out)
{
    uint16_t w[3];
    int rc = read_words(dev, SCD4X_CMD_READ_MEASUREMENT, w, 3);
    if (rc != SCD4X_OK) {
        return rc;
    }
    /* Section 3.6.2: CO2 = word0; T = -45 + 175 * word1 / (2^16 - 1);
     * RH = 100 * word2 / (2^16 - 1). Rounded to nearest. */
    out->co2_ppm = w[0];
    out->t_mdeg_c = -45000 + (int32_t)(((int64_t)175000 * w[1] + 32767) / 65535);
    out->rh_mpct = (int32_t)(((int64_t)100000 * w[2] + 32767) / 65535);
    return SCD4X_OK;
}

int scd4x_set_ambient_pressure(scd4x_t *dev, uint32_t pa)
{
    if (pa < 70000 || pa > 120000) { /* the valid range (Section 3.7.5) */
        return SCD4X_E_ARG;
    }
    uint16_t arg = (uint16_t)((pa + 50) / 100); /* word = pressure / 100 Pa */
    return send(dev, SCD4X_CMD_AMBIENT_PRESSURE, &arg, 1);
}
