# scd4x-driver

A small, MCU-independent C driver for the **Sensirion SCD4x** CO₂ sensors (SCD40, SCD41,
SCD43) on I²C. Written from the SCD4x datasheet (Version 1.7, April 2025).

- **No platform code.** You give it one I²C callback and a microsecond delay.
- **Never blocks for long:** the slow steps (500 ms to stop, 5 s for a single shot) return
  at once with the time to wait as a constant, so a program with a user interface can use
  a timer. The driver only waits the 1 ms before a read command's answer.
- Periodic, low-power periodic and single-shot measurements, data-ready, power down and
  wake up (SCD41/43), serial number, and **pressure compensation** from a pressure sensor
  nearby.
- CO₂ in ppm, temperature and humidity in milli-units. CRC-checked.
- No allocation, C11, MIT licence.

## Status

> ⚠️ **Untested on real hardware.** Checked against a fake sensor written from the
> datasheet, including its own example values.

**Not included:** calibration commands (forced recalibration, self-calibration settings,
persist settings), temperature offset and altitude. `scd4x_command()` sends any command
without data.

## Using it

```c
#include "scd4x.h"

static const scd4x_bus_t bus = {NULL, my_i2c_xfer, my_delay_us};
static scd4x_t co2 = {&bus};

scd4x_command(&co2, SCD4X_CMD_STOP_PERIODIC);   /* in case it was left running */
/* ... wait SCD4X_STOP_MS ... */
scd4x_command(&co2, SCD4X_CMD_START_PERIODIC);
/* every few seconds: */
bool ready;
scd4x_reading_t r;
if (scd4x_data_ready(&co2, &ready) == SCD4X_OK && ready && scd4x_read(&co2, &r) == SCD4X_OK) {
    printf("%u ppm\n", r.co2_ppm);
}
```

Periodic mode draws about 15 mA at 3.3 V on average with peaks to ~200 mA: stop it, or
power the sensor down, whenever nobody needs readings.

## Building and testing

```sh
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

Used by [Almanac](https://github.com/BatteryJuice4/Almanac), a handheld PDA.
