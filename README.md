> **Note:** This is a vibe coded project and was built by Claude Code, working iteratively with the project owner across design, implementation, review, testing, and fixes, feel free to add your own tests and verification, open issues or reuse.

# ESP-01 Power Meter + Mini Oscilloscope

A pocket-size DC power meter and multi-signal mini oscilloscope built on an ESP8266 **ESP-01**, an **INA219** current/power sensor, and a **SSD1306 128×64 OLED** — all sharing one I²C bus and driven by just two push buttons.

**Signals:** Current (mA) · Voltage (V) · Power (mW) · accumulated Energy (mWh)

## Project status: complete (closed 2026-12-04)

| Target | Status |
|---|---|
| ESP-01 1 MB (`esp01_1m`, default) | Builds cleanly and verified working on real hardware. RAM 36.0 % (29.5 KB), flash 37.7 % (287 KB). |
| ESP-01 512 KB (`esp01_512k`) | Same code as above; not built or tested separately. |
| ESP32 (`esp32`) / ESP32-C3 (`esp32c3`) | Pin maps and build envs exist, but they have **not** been compiled or tested on hardware. |

No further development is planned. Issues and pull requests are still welcome.

## Features

- **Data mode** — live voltage, current, power, and accumulated energy, with flashing over-voltage / over-current warnings per range
- **Scope mode** — rolling 128-sample waveform of current, voltage, or power with auto-scaling amplitude, plus fixed ±400 mA / ±2 A scales for current
- **Auto-ranging** — the INA219 range (32V/2A → 32V/1A → 16V/400mA) can be switched manually or left in `Auto`, which upgrades instantly at 80 % of range and downgrades with hysteresis to avoid oscillation
- **Persistence** — energy total saved to flash hourly; mode/range/scope settings saved on every change and restored at boot
- **Robust sensor handling** — the INA219 is probed continuously; if it disappears, an error screen shows and the firmware reconnects automatically (no reboot needed)
- WiFi is fully disabled at boot — this is a measurement tool, all power goes to measuring

## Hardware

| Part | Role | I²C address |
|---|---|---|
| ESP8266 ESP-01 (1 MB flash) | MCU | — |
| INA219 breakout | Voltage/current/power sensor | `0x40` |
| SSD1306 128×64 OLED | Display | `0x3C` |
| 2× push buttons | Mode + Set | — |

### Wiring

```
                 ESP-01
               ┌────────┐
   SDA  ───────│ GPIO0  │
   SCL  ───────│ GPIO2  │
   Mode ───────│ GPIO1  │ (TX)
   Set  ───────│ GPIO3  │ (RX)
               └────────┘

  GPIO0 (SDA) ──┬── INA219 SDA ──┬── OLED SDA
  GPIO2 (SCL) ──┴── INA219 SCL ──┴── OLED SCL
  3V3  ── VCC of INA219 + OLED
  GND  ── GND of INA219 + OLED
  Buttons: one leg to the GPIO, other leg to GND (active-low,
           internal pull-ups are used)
```

The load is measured through the INA219's shunt (VIN+ from your power source, VIN− to the load). The meter sits inline with a power source, so all displayed signals are treated as unsigned.

> ⚠️ **Button hardware note:** GPIO1 (TX) is actively driven HIGH by the boot ROM during reset — holding the Mode button at power-on shorts a driven output to GND. A ~470 Ω series resistor on each button protects the pins.

> ⚠️ **No serial (ESP-01):** GPIO1/3 are the UART pins, repurposed as buttons. The firmware never calls `Serial.begin()`, and you can't use a serial monitor at runtime. The boot ROM still prints at **74880 baud** on reset, which is handy for diagnosing boot problems. (Not an issue on the ESP32 targets — their buttons are on ordinary GPIOs.)

### Pins on ESP32 targets

The firmware also builds for classic ESP32 and ESP32-C3 (pin maps in `config.h`):

| Signal | ESP-01 | ESP32 | ESP32-C3 |
|---|---|---|---|
| SDA | GPIO0 | GPIO21 | GPIO4 |
| SCL | GPIO2 | GPIO22 | GPIO5 |
| Mode button | GPIO1 | GPIO32 | GPIO6 |
| Set button | GPIO3 | GPIO33 | GPIO7 |

## Using it

The splash screen reminds you of the button map. Short and long (≥ 1 s) presses do different things:

| Button | Press | Data mode | Scope mode |
|---|---|---|---|
| **Mode** (GPIO1) | short | switch to scope | switch to data |
| **Mode** | long | reset energy counter (display flashes to confirm) | same |
| **Set** (GPIO3) | short | cycle INA219 range: 32V/2A → 32V/1A → 16V/400mA → Auto | cycle scope signal: I → V → P |
| **Set** | long | — | cycle scope config: 20ms/Auto → 100ms/Auto → 20ms/400mA → 20ms/2A |

The fixed-mA scope scales only apply to current; for voltage/power they fall back to auto-scale (the header shows the effective config). All settings persist across power cycles.

If the OLED shows **`!! SENSOR ERROR !!`**, the INA219 isn't answering at `0x40` — check wiring, power, and the A0/A1 address jumpers. The firmware retries every second and recovers by itself.

## Building & flashing

### PlatformIO (primary)

```sh
pio run -t upload                  # 1 MB ESP-01/ESP-01S (default)
pio run -e esp01_512k -t upload    # old 512 KB ESP-01
pio run -e esp32 -t upload         # classic ESP32 devkit
pio run -e esp32c3 -t upload       # ESP32-C3 devkit
```

Library versions are pinned in `platformio.ini` to the exact versions verified on hardware (Adafruit SSD1306 2.5.17, GFX 1.12.6, INA219 1.2.3).

Opening the folder in VS Code offers the recommended extensions (PlatformIO IDE, pioarduino IDE, ESP exception decoder) from `.vscode/extensions.json`.

### Arduino IDE (alternative)

Open `ESP01_PowerMeter_Scope/ESP01_PowerMeter_Scope.ino` — a self-contained single-file variant of the same code, kept in sync manually. Board **Generic ESP8266 Module** (verified with ESP8266 core 3.1.2), Flash Mode **DOUT**, and install the three Adafruit libraries above at the same versions.

### ESP-01 flashing notes

- **Flash Mode must be DOUT.** Most ESP-01 modules cannot boot a QIO image — it flashes fine but never runs. `platformio.ini` already forces this; in the Arduino IDE set it in Tools ▸ Flash Mode.
- To enter the bootloader: hold GPIO0 to GND while powering on (or use a programmer that does it for you). The buttons share the UART pins, so make sure neither button is pressed while flashing.
- Blank screen after flashing? Run `pio device monitor` (74880 baud) and reset the board — the boot ROM output tells you whether it's booting at all.

## Code layout

```
include/config.h    all compile-time settings (pins, thresholds, timings)
include/types.h     enums & structs
include/globals.h   shared objects & state      → src/globals.cpp
include/ina.h       INA219 control & readout    → src/ina.cpp
include/buttons.h   button FSM & actions        → src/buttons.cpp
include/scope.h     scope buffer & drawing      → src/scope.cpp
include/ui.h        data/error screens          → src/ui.cpp
include/storage.h   EEPROM persistence          → src/storage.cpp
src/main.cpp        setup() + non-blocking main loop
```

Everything is tunable from `config.h`: pins, I²C addresses, debounce/long-press timing, auto-range thresholds, refresh rates, auto-scale floors, and the EEPROM layout. Set `ENABLE_ENERGY_LOGGING 0` to strip energy persistence entirely.

EEPROM map (14 bytes): energy `double` at 0–7, magic `0xBE` at 8; settings (mode, range, scope config, scope signal) at 9–12, magic `0xA7` at 13. Energy is written hourly; settings on every button press.

## License

MIT, see [LICENSE](LICENSE).
