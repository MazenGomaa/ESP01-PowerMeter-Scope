// ============================================================
//  CONFIGURABLE SETTINGS
// ============================================================
#pragma once

// ── Pin assignment per target ────────────────────────────────
// I²C bus (shared by INA219 + OLED) and the two active-low buttons
// (internal pull-ups are used on every target).
#if defined(ESP8266)
// ESP-01: I²C on GPIO0/2, buttons on the UART pins.
// ⚠ GPIO1 (TX) is actively driven HIGH by the boot ROM during reset, so
//   holding the Mode button at power-on shorts a driven output to GND.
//   A ~470 Ω series resistor on each button protects the pins.
// ⚠ Do NOT call Serial.begin() on this target — GPIO1/3 are buttons.
#define PIN_SDA                 0
#define PIN_SCL                 2
#define PIN_BTN_MODE            1           // GPIO1 (TX)
#define PIN_BTN_SET             3           // GPIO3 (RX)
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
// ESP32-C3: plain GPIOs, clear of the strapping pins (2, 8, 9).
#define PIN_SDA                 4
#define PIN_SCL                 5
#define PIN_BTN_MODE            6
#define PIN_BTN_SET             7
#elif defined(ESP32)
// Classic ESP32: standard I²C pins; 32/33 have internal pull-ups and
// are not strapping pins.
#define PIN_SDA                 21
#define PIN_SCL                 22
#define PIN_BTN_MODE            32
#define PIN_BTN_SET             33
#else
#error "Unsupported target - add a pin map here in config.h"
#endif

// OLED
#define OLED_ADDR               0x3C
#define OLED_W                  128
#define OLED_H                  64

// Button timing
#define DEBOUNCE_MS             50UL
#define LONG_PRESS_MS           1000UL

// INA219
#define INA219_ADDR             0x40        // default I²C address
#define INA_SETTLE_MS           15UL
#define INA_RECONNECT_MS        1000UL      // how often to retry when disconnected

// Auto-range tuning
// DOWN_COUNT : consecutive low readings required before narrowing range.
//              2 = ~40 ms response (snappy). Raise to reduce oscillation risk.
// DOWN_THRESH : fraction of next-range max below which downgrade is considered.
//              0.40 = signal must be < 40% of next range's ceiling to downgrade.
// UP_THRESH   : fraction of current-range max above which upgrade fires instantly.
//              0.80 = upgrade at 80% of ceiling (leaves 20% headroom).
#define AUTORANGE_DOWN_COUNT    2
#define AUTORANGE_DOWN_THRESH   0.40f
#define AUTORANGE_UP_THRESH     0.80f

// Display
#define FLASH_INTERVAL_MS       280UL
#define DRAW_INTERVAL_MS        33UL        // ~30 fps
#define SCOPE_HDR_H             11          // header bar height (px)

// Energy / EEPROM — two independent blocks in flash
//   Block A (energy) : bytes 0–8   (8-byte double + 1-byte magic)
//   Block B (settings): bytes 9–13 (4 settings bytes + 1-byte magic)
#define EEPROM_ENERGY_ADDR          0
#define EEPROM_MAGIC_ADDR           8
#define EEPROM_MAGIC_VAL            0xBE
#define EEPROM_SETTINGS_ADDR        9       // gMode, gInaRange, gScopeCfg, gScopeSignal
#define EEPROM_SETTINGS_MAGIC_ADDR  13
#define EEPROM_SETTINGS_MAGIC_VAL   0xA7
#define EEPROM_TOTAL_SIZE           14      // total bytes to allocate
#define EEPROM_SAVE_INTERVAL_MS     3600000UL

// Set to 0 to strip EEPROM energy logging
#define ENABLE_ENERGY_LOGGING   1

// Overrange limits per INA219 range
#define OVR_V_32V_2A            32.0f
#define OVR_I_32V_2A            2000.0f
#define OVR_V_32V_1A            32.0f
#define OVR_I_32V_1A            1000.0f
#define OVR_V_16V_400MA         16.0f
#define OVR_I_16V_400MA         400.0f

// Plausibility guard for raw INA219 readings
#define INA_MIN_V               -0.5f
#define INA_MAX_V               40.0f
#define INA_MIN_I               -3200.0f
#define INA_MAX_I                3200.0f

// Auto-scale floor per signal (prevents scale collapsing on a quiet signal)
#define AUTOSCALE_FLOOR_I_MA    10.0f
#define AUTOSCALE_FLOOR_V_V     0.5f
#define AUTOSCALE_FLOOR_P_MW    10.0f
