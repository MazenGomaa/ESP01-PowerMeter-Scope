/*
 * ============================================================
 *  ESP-01  Power Meter  +  Multi-Signal Mini Oscilloscope
 *  Signals: Current (mA), Voltage (V), Power (mW)
 * ============================================================
 *
 *  Hardware
 *  --------
 *    MCU     : ESP8266 ESP-01
 *    Sensor  : INA219 power monitor  (I²C addr 0x40)
 *    Display : SSD1306 128×64 OLED   (I²C addr 0x3C)
 *    Buttons : Mode → GPIO1 (TX), Set → GPIO3 (RX), active-low
 *
 *  Wiring (I²C shared bus)
 *  -----------------------
 *    GPIO0 → SDA  (INA219 + OLED)
 *    GPIO2 → SCL  (INA219 + OLED)
 *    3V3   → VCC of both INA219 and OLED
 *    GND   → GND of both
 *    GPIO1 → Mode button (other leg to GND)
 *    GPIO3 → Set  button (other leg to GND)
 *
 *  Oscilloscope Button Map (scope mode)
 *  -------------------------------------
 *    Set SHORT press → cycle signal:   I(mA) → V(V) → P(mW) → …
 *    Set LONG  press → cycle config:   20ms/Auto → 100ms/Auto →
 *                                      20ms/400mA → 20ms/2A → …
 *                                      (fixed-mA configs auto-override
 *                                       to auto-scale for V and P)
 *
 *  File layout
 *  -----------
 *    include/config.h   compile-time settings
 *    include/types.h    enums & structs
 *    include/globals.h  shared objects & state   (src/globals.cpp)
 *    include/ina.h      INA219 control & readout (src/ina.cpp)
 *    include/buttons.h  button FSM & actions     (src/buttons.cpp)
 *    include/scope.h    scope buffer & draw      (src/scope.cpp)
 *    include/ui.h       data/error screens       (src/ui.cpp)
 *    include/storage.h  EEPROM persistence       (src/storage.cpp)
 *    src/main.cpp       setup() & loop()
 *
 *  ⚠  Do NOT call Serial.begin() — GPIO1/3 are used as button pins.
 *
 * ============================================================
 */

#include <Arduino.h>
#include <Wire.h>
#ifdef ESP8266
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif
#include <EEPROM.h>

#include "globals.h"
#include "ina.h"
#include "buttons.h"
#include "scope.h"
#include "ui.h"
#include "storage.h"

// ============================================================
//  SETUP
// ============================================================
void setup() {
    WiFi.mode(WIFI_OFF);
#ifdef ESP8266
    WiFi.forceSleepBegin();   // ESP8266-only API; WIFI_OFF suffices on ESP32
#endif
    delay(1);

    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(400000);

    pinMode(PIN_BTN_MODE, INPUT_PULLUP);
    pinMode(PIN_BTN_SET,  INPUT_PULLUP);

    // Retry a few times — a failed OLED init would otherwise be silent
    // (no serial available; GPIO1/3 are button pins). If it still fails
    // we continue anyway: drawing to an absent display is harmless.
    bool oledOk = false;
    for (uint8_t i = 0; i < 3 && !oledOk; i++) {
        oledOk = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
        if (!oledOk) delay(100);
    }
    display.setTextColor(SSD1306_WHITE);
    display.cp437(true);

    display.clearDisplay();
    display.setTextSize(1);
    display.setCursor(10, 10); display.print(F("  Power Meter v2.0"));
    display.setCursor(10, 22); display.print(F("  + Multi-Ch Scope"));
    display.setCursor(4,  36); display.print(F("Set:sig  Lng:cfg"));
    display.setCursor(4,  48); display.print(F("Mde:sw Lng:rst"));
    display.display();

    memset(gScopeBuf, 0, sizeof(gScopeBuf));

    EEPROM.begin(EEPROM_TOTAL_SIZE);
    settingsLoad();   // restore gMode, gInaRange, gScopeCfg, gScopeSignal
#if ENABLE_ENERGY_LOGGING
    eepromLoad();
    gLastEepromMs = millis();
#endif

    // Connect AFTER settingsLoad() so the restored range is actually
    // written to the INA219 calibration registers (not just the variable).
    inaConnect();   // attempt first connection; gInaOk set inside

    gScopePeak = autoScaleFloor();   // floor for the restored scope signal

    delay(1200);

    unsigned long now = millis();
    gLastSampleMs = gLastDrawMs = gFlashMs = now;
}

// ============================================================
//  MAIN LOOP
// ============================================================
void loop() {
    unsigned long now = millis();

    updateBtn(gBtnMode);
    updateBtn(gBtnSet);
    handleBtns();

    // ── INA219 reconnect (non-blocking, retried every INA_RECONNECT_MS) ──
    if (!gInaOk && (now - gLastReconnectMs >= INA_RECONNECT_MS)) {
        gLastReconnectMs = now;
        inaConnect();
    }

    uint16_t samplePeriod =
        (gMode == MODE_SCOPE && gScopeCfg == SC_100MS_AUTO) ? 100 : 20;

    if (gInaSettling && (now - gInaSettleStart >= INA_SETTLE_MS)) {
        gInaSettling = false;
    }

    if (gInaOk && !gInaSettling && (now - gLastSampleMs >= samplePeriod)) {
        gLastSampleMs = now;
        readINA();
        pushSample();
    }

    if (now - gFlashMs >= FLASH_INTERVAL_MS) {
        gFlashMs    = now;
        gFlashState = !gFlashState;
    }

    if (now - gLastDrawMs >= DRAW_INTERVAL_MS) {
        gLastDrawMs = now;
        display.clearDisplay();
        if      (!gInaOk)            drawErrorScreen();
        else if (gMode == MODE_DATA) drawDataMode();
        else                         drawScopeMode();
        display.display();
    }

#if ENABLE_ENERGY_LOGGING
    if (now - gLastEepromMs >= EEPROM_SAVE_INTERVAL_MS) {
        gLastEepromMs = now;
        eepromSave();
    }
#endif
}
